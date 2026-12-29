#include "CenizaBossSealActor.h"

#include "CenizaFeedbackSubsystem.h"
#include "CenizaGuardianAssets.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaSeal, Log, All);

namespace
{
	/** The barrier stops whatever is up to this high (cm) over the floor, and starts this far under it: shapes, not game balance. */
	constexpr double SealHeight = 500.0;
	constexpr double SealSunk = 50.0;
	/** What is seen: the crown of the lattice, the tall shards at its ends and the short ones along its foot. */
	constexpr double LatticeHeight = 330.0;
	constexpr double PostHeight = 440.0;
	constexpr double PostWidth = 58.0;
	constexpr double StubSpacing = 110.0;
	constexpr double StubHeight = 62.0;
	constexpr double StubWidth = 22.0;
	/** Seconds it takes to rise out of the floor and to sink back. */
	constexpr double CloseSeconds = 0.35;
	constexpr double OpenSeconds = 0.6;

	const TCHAR* const LatticePath = TEXT("/Game/VFX/M_CrystalSeal.M_CrystalSeal");
	const TCHAR* const QuadPath = TEXT("/Game/VFX/SM_CombatQuad.SM_CombatQuad");
	const FName RiseName(TEXT("Rise"));
} // namespace

ACenizaBossSeal::ACenizaBossSeal()
{
	// It only ticks while it rises or sinks.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
	SetRootComponent(Blocker);
	// A static body: walls, to whatever sweeps the static world (shots, blows, the sight of the ground).
	Blocker->SetCollisionObjectType(ECC_WorldStatic);
	Blocker->SetCollisionResponseToAllChannels(ECR_Block);
	Blocker->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Blocker->SetGenerateOverlapEvents(false);
	Blocker->SetCanEverAffectNavigation(false);
	Blocker->CanCharacterStepUpOn = ECB_No;
}

void ACenizaBossSeal::Configure(const FBox2D& Area, double FloorZ)
{
	const FVector2D Centre = Area.GetCenter();
	const FVector2D Half = Area.GetExtent();
	const double HalfHeight = (SealHeight + SealSunk) * 0.5;
	Blocker->SetBoxExtent(FVector(Half.X, Half.Y, HalfHeight));
	SetActorLocation(FVector(Centre.X, Centre.Y, FloorZ - SealSunk + HalfHeight));
	for (UStaticMeshComponent* Shard : Shards)
	{
		if (Shard)
		{
			Shard->DestroyComponent();
		}
	}
	Shards.Reset();
	ShardPlaces.Reset();
	if (Lattice)
	{
		Lattice->DestroyComponent();
		Lattice = nullptr;
	}
	bClosed = false;
	Rise = 0.0;
	SetActorTickEnabled(false);
	Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Along the longer side of the doorway.
	const bool bAlongY = Half.Y >= Half.X;
	const double HalfSpan = bAlongY ? Half.Y : Half.X;
	const FVector Axis = bAlongY ? FVector::RightVector : FVector::ForwardVector;
	/** The floor, from the middle of the blocker. */
	const double Floor = -HalfHeight + SealSunk;

	const auto MakePart = [this](UStaticMesh* Shape)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
		Part->SetStaticMesh(Shape);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetReceivesDecals(false);
		Part->SetCastShadow(false);
		Part->SetupAttachment(Blocker);
		Part->SetVisibility(false);
		Part->RegisterComponent();
		return Part;
	};

	UStaticMesh* Quad = LoadObject<UStaticMesh>(nullptr, QuadPath);
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, LatticePath);
	if (Quad && Base)
	{
		Lattice = MakePart(Quad);
		LatticeMaterial = UMaterialInstanceDynamic::Create(Base, this);
		Lattice->SetMaterial(0, LatticeMaterial);
		// The square is 100 cm on X and Y: stood up along the doorway, from the floor to the crown.
		const FQuat Stood = FRotationMatrix::MakeFromXY(Axis, FVector::UpVector).ToQuat();
		Lattice->SetRelativeTransform(
			FTransform(Stood, FVector(0.0, 0.0, Floor + LatticeHeight * 0.5), FVector(HalfSpan * 0.02, LatticeHeight * 0.01, 1.0)));
		const FVector Foot = GetActorLocation() + FVector(0.0, 0.0, Floor);
		LatticeMaterial->SetVectorParameterValue(TEXT("Centre"), FLinearColor(Foot.X, Foot.Y, Foot.Z, 0.0f));
		LatticeMaterial->SetVectorParameterValue(TEXT("Axis"), FLinearColor(Axis.X, Axis.Y, Axis.Z, 0.0f));
		LatticeMaterial->SetScalarParameterValue(TEXT("HalfWidth"), static_cast<float>(HalfSpan));
		LatticeMaterial->SetScalarParameterValue(TEXT("Height"), static_cast<float>(LatticeHeight));
	}
	else
	{
		UE_LOG(LogCenizaSeal, Error, TEXT("The lattice of the barrier was not found: run import.ps1 -Script build_combat_fx.py."));
	}

	UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, CenizaGuardianAssets::ShardMeshPath);
	if (!Shape)
	{
		UE_LOG(LogCenizaSeal, Error, TEXT("The shard mesh was not found (%s)."), CenizaGuardianAssets::ShardMeshPath);
		return;
	}
	// The longest side of the shard stands upright, whatever way it was modelled.
	const FBoxSphereBounds Bounds = Shape->GetBounds();
	const FVector Extent = Bounds.BoxExtent.ComponentMax(FVector(1.0));
	const int32 Long = Extent.X >= Extent.Y && Extent.X >= Extent.Z ? 0 : (Extent.Y >= Extent.Z ? 1 : 2);
	const FVector LongAxis = Long == 0 ? FVector::ForwardVector : (Long == 1 ? FVector::RightVector : FVector::UpVector);
	const FQuat Upright = FQuat::FindBetweenNormals(LongAxis, FVector::UpVector);
	const auto AddShard = [&](double Along, double Width, double Height)
	{
		FVector Scale(Width * 0.5 / Extent.X, Width * 0.5 / Extent.Y, Width * 0.5 / Extent.Z);
		Scale[Long] = Height * 0.5 / Extent[Long];
		const FVector Middle = Axis * Along + FVector(0.0, 0.0, Floor + Height * 0.5);
		// The pivot of the mesh need not be at its middle.
		const FTransform Where(Upright, Middle - Upright.RotateVector(Bounds.Origin * Scale), Scale);
		UStaticMeshComponent* Shard = MakePart(Shape);
		Shard->SetRelativeTransform(Where);
		Shards.Add(Shard);
		ShardPlaces.Add(Where);
	};
	AddShard(-HalfSpan, PostWidth, PostHeight);
	AddShard(HalfSpan, PostWidth, PostHeight);
	const int32 Count = FMath::Clamp(FMath::FloorToInt32(2.0 * HalfSpan / StubSpacing), 1, 32);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		AddShard(((Index + 0.5) / Count - 0.5) * 2.0 * HalfSpan, StubWidth, StubHeight);
	}
}

void ACenizaBossSeal::SetClosed(bool bInClosed)
{
	bClosed = bInClosed;
	Blocker->SetCollisionEnabled(bClosed ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	const double Goal = bClosed ? 1.0 : 0.0;
	if (IsReduceMotion())
	{
		ShowRise(Goal);
		SetActorTickEnabled(false);
		return;
	}
	SetActorTickEnabled(Rise != Goal);
}

void ACenizaBossSeal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Goal = bClosed ? 1.0 : 0.0;
	ShowRise(FMath::FInterpConstantTo(Rise, Goal, static_cast<double>(DeltaSeconds), 1.0 / (bClosed ? CloseSeconds : OpenSeconds)));
	if (Rise == Goal)
	{
		SetActorTickEnabled(false);
	}
}

void ACenizaBossSeal::ShowRise(double Value)
{
	Rise = Value;
	const bool bShow = Rise > 0.0;
	if (Lattice)
	{
		Lattice->SetVisibility(bShow);
		LatticeMaterial->SetScalarParameterValue(RiseName, static_cast<float>(Rise));
	}
	for (int32 Index = 0; Index < Shards.Num(); ++Index)
	{
		if (UStaticMeshComponent* Shard = Shards[Index])
		{
			FTransform Where = ShardPlaces[Index];
			Where.AddToTranslation(FVector(0.0, 0.0, -(1.0 - Rise) * (Index < 2 ? PostHeight : StubHeight)));
			Shard->SetRelativeTransform(Where);
			Shard->SetVisibility(bShow);
		}
	}
}

bool ACenizaBossSeal::IsReduceMotion() const
{
	const UGameInstance* Instance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UCenizaFeedbackSubsystem* Feedback = Instance ? Instance->GetSubsystem<UCenizaFeedbackSubsystem>() : nullptr;
	return Feedback && Feedback->IsReduceMotion();
}
