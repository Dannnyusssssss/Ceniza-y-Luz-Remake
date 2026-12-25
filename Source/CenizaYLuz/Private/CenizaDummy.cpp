#include "CenizaDummy.h"

#include "CenizaBalance.h"
#include "CenizaCharacterAssets.h"
#include "CenizaCombatSubsystem.h"
#include "CenizaFeedbackSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaDummy, Log, All);

using namespace Ceniza;

namespace
{
	const FName HitFlashParameter(TEXT("HitFlash"));
	/** The dummy's mesh (exported from Blender) faces +X, as the actor, which the game turns toward the player: no yaw offset. */
	constexpr float DummyMeshYawDegrees = 0.0f;
} // namespace

ACenizaDummy::ACenizaDummy()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	// The actor's origin is at the dummy's feet; the capsule and the mesh hang from it.
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Body = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeRotation(FRotator(0.0f, DummyMeshYawDegrees, 0.0f));
}

void ACenizaDummy::BeginPlay()
{
	Super::BeginPlay();

	if (!CenizaBalance::LoadDummyParams(Params))
	{
		UE_LOG(LogCenizaDummy, Error, TEXT("The dummy's numbers could not be read from DT_Balance: it stays inert."));
		return;
	}
	if (const UGameInstance* Instance = GetGameInstance())
	{
		if (const UCenizaFeedbackSubsystem* Feedback = Instance->GetSubsystem<UCenizaFeedbackSubsystem>())
		{
			FlashDuration = Feedback->GetTuning().FlashDuration;
		}
	}

	UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, CenizaCharacterAssets::DummyMeshPath);
	if (!Shape)
	{
		UE_LOG(LogCenizaDummy, Error, TEXT("The dummy's mesh was not found (%s)."), CenizaCharacterAssets::DummyMeshPath);
	}
	else
	{
		Mesh->SetStaticMesh(Shape);
		// The mesh's lowest point stands on the actor's origin whatever its own origin is.
		const FBoxSphereBounds Bounds = Shape->GetBounds();
		Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, -(Bounds.Origin.Z - Bounds.BoxExtent.Z)));
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			Materials.Add(Mesh->CreateAndSetMaterialInstanceDynamic(Slot));
		}
	}

	// The capsule is as tall as the mesh and as wide as the data says. The mesh itself has no collision: its arms are wider
	// than the strike zone, and the blows are resolved against this capsule only.
	const float HalfHeight = Shape ? Shape->GetBounds().BoxExtent.Z : static_cast<float>(Params.Radius);
	Body->SetCapsuleSize(static_cast<float>(Params.Radius), FMath::Max(HalfHeight, static_cast<float>(Params.Radius)));
	Body->SetRelativeLocation(FVector(0.0f, 0.0f, Body->GetScaledCapsuleHalfHeight()));

	Logic.Reset(Params, LogicTargetId);
	SetFlashIntensity(0.0f);
	bReady = true;

	if (UCenizaCombatSubsystem* Combat = GetWorld()->GetSubsystem<UCenizaCombatSubsystem>())
	{
		Combat->RegisterDummy(this);
	}
}

void ACenizaDummy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UCenizaCombatSubsystem* Combat = World->GetSubsystem<UCenizaCombatSubsystem>())
		{
			Combat->UnregisterDummy(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

bool ACenizaDummy::TryReceiveSwing(const FVector2D& AttackerPos, double FacingYaw, const FComboStepParams& Swing, int32 SwingId, int64 Step,
	TArray<FLogicEvent>& Events, FIsStrikeBlocked IsBlocked)
{
	if (!bReady || Logic.IsDown())
	{
		return false;
	}
	const FVector Location = GetActorLocation();
	const FVector2D Position(Location.X, Location.Y);
	if (Logic.HasTakenSwing(SwingId) || !IsInStrikeZone(AttackerPos, FacingYaw, Position, Params.Radius, Swing.Range, Swing.HalfArc) ||
		!IsStrikeLineClear(AttackerPos, Position, Params.Radius, IsBlocked))
	{
		return false;
	}
	if (!Logic.ReceiveHit(SwingId, Swing.Damage, Step, Events))
	{
		return false;
	}

	StartFlash();
	if (Logic.IsDown())
	{
		ShowStanding(false);
		SetActorTickEnabled(true);
	}
	return true;
}

void ACenizaDummy::StartFlash()
{
	// Every flash goes through the limiter: at most 3 a second, none with "Reduce flashing".
	const UGameInstance* Instance = GetGameInstance();
	UCenizaFeedbackSubsystem* Feedback = Instance ? Instance->GetSubsystem<UCenizaFeedbackSubsystem>() : nullptr;
	if (!Feedback || !(FlashDuration > 0.0) || !Feedback->AuthorizeFlash())
	{
		return;
	}
	FlashLeft = FlashDuration;
	bFlashing = true;
	SetFlashIntensity(1.0f);
	SetActorTickEnabled(true);
}

void ACenizaDummy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bFlashing)
	{
		FlashLeft -= DeltaSeconds;
		if (FlashLeft <= 0.0)
		{
			bFlashing = false;
			SetFlashIntensity(0.0f);
		}
		else
		{
			SetFlashIntensity(static_cast<float>(FlashLeft / FlashDuration));
		}
	}

	if (Logic.IsDown())
	{
		Logic.Advance(DeltaSeconds, Params);
		if (!Logic.IsDown())
		{
			ShowStanding(true);
		}
	}

	if (!bFlashing && !Logic.IsDown())
	{
		SetActorTickEnabled(false);
	}
}

void ACenizaDummy::ShowStanding(bool bStanding)
{
	Mesh->SetVisibility(bStanding);
	Body->SetCollisionEnabled(bStanding ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}

void ACenizaDummy::SetFlashIntensity(float Intensity)
{
	FlashIntensity = Intensity;
	for (UMaterialInstanceDynamic* Material : Materials)
	{
		if (Material)
		{
			Material->SetScalarParameterValue(HitFlashParameter, Intensity);
		}
	}
}
