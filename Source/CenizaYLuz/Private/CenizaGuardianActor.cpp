#include "CenizaGuardianActor.h"

#include "Animation/AnimSequence.h"
#include "CenizaEnemyAssets.h"
#include "CenizaGuardianAnimInstance.h"
#include "CenizaGuardianAssets.h"
#include "CenizaInputTuning.h"
#include "CenizaMovement.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaGuardian, Log, All);

using namespace Ceniza;

namespace
{
	/** As the enemies: the post-process contour skips it (its overlay draws the outline). */
	constexpr int32 GuardianStencilValue = 1;
	/** A change of a material parameter smaller than this is not worth sending. */
	constexpr float MaterialEpsilon = 1e-3f;
	/** How far above and below the floor of the room the ground is looked for. */
	constexpr double FloorReachUp = 150.0;
	constexpr double FloorReachDown = 300.0;
	/** Turn between one spike and the next, so they do not all look the same. */
	constexpr float SpikeTurnDegrees = 73.0f;

	const FName CoreSocket(TEXT("Core"));
	const FName CoreGlowName(TEXT("CoreGlow"));

	template<typename AssetType>
	AssetType* LoadPart(const TCHAR* Path, int32& Missing)
	{
		AssetType* Asset = LoadObject<AssetType>(nullptr, Path);
		if (!Asset)
		{
			++Missing;
			UE_LOG(LogCenizaGuardian, Error, TEXT("An asset of the Guardian was not found (%s): that part will not be seen."), Path);
		}
		return Asset;
	}

	void SetScalar(const TArray<TObjectPtr<UMaterialInstanceDynamic>>& Materials, FName Name, float Value, float& Last)
	{
		if (FMath::Abs(Value - Last) <= MaterialEpsilon && !(Value != Last && (Value <= 0.0f || Value >= 1.0f)))
		{
			return;
		}
		Last = Value;
		for (UMaterialInstanceDynamic* Material : Materials)
		{
			if (Material)
			{
				Material->SetScalarParameterValue(Name, Value);
			}
		}
	}
} // namespace

ACenizaGuardian::ACenizaGuardian()
{
	// The boss subsystem tells it what to draw: the actor never ticks by itself.
	PrimaryActorTick.bCanEverTick = false;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	SetRootComponent(Capsule);
	// It only shuts the way to the pawns. The camera passes, as with the other enemies: it never jumps because of a body.
	Capsule->SetCollisionObjectType(ECC_Pawn);
	Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Capsule->CanCharacterStepUpOn = ECB_No;
	Capsule->SetGenerateOverlapEvents(false);
	Capsule->SetCanEverAffectNavigation(false);

	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Armor = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Armor"));
	Body->SetupAttachment(Capsule);
	Armor->SetupAttachment(Body);
	for (USkeletalMeshComponent* Mesh : {Body.Get(), Armor.Get()})
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetRenderCustomDepth(true);
		Mesh->SetCustomDepthStencilValue(GuardianStencilValue);
		// The warnings are painted on the ground, not on its feet.
		Mesh->SetReceivesDecals(false);
	}
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Body->SetAnimInstanceClass(UCenizaGuardianAnimInstance::StaticClass());
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
}

int32 ACenizaGuardian::Configure(const FGuardianParams& Params, const FGuardianViewParams& InView)
{
	View = InView;
	int32 Missing = 0;
	Materials.Reset();

	USkeletalMesh* Shape = LoadPart<USkeletalMesh>(CenizaGuardianAssets::BodyMeshPath, Missing);
	Body->SetSkeletalMesh(Shape);
	Armor->SetSkeletalMesh(LoadPart<USkeletalMesh>(CenizaGuardianAssets::ArmorMeshPath, Missing));
	// One skeleton: the armour takes the pose of the body.
	Armor->SetLeaderPoseComponent(Body);

	HalfHeight = Shape ? FMath::Max(static_cast<double>(Shape->GetBounds().BoxExtent.Z), Params.Radius) : Params.Radius;
	Capsule->SetCapsuleSize(static_cast<float>(Params.Radius), static_cast<float>(HalfHeight));
	Body->SetRelativeLocation(FVector(0.0, 0.0, -HalfHeight));
	Body->SetRelativeRotation(FRotator(0.0f, CenizaInputTuning::CharacterMeshYawDegrees, 0.0f));
	if (Shape)
	{
		LoadBodyMaterials(*Body);
		LoadBodyMaterials(*Armor);
	}

	AnimInstance = Cast<UCenizaGuardianAnimInstance>(Body->GetAnimInstance());
	if (AnimInstance)
	{
		TArray<UAnimSequence*> Clips;
		for (int32 Index = 0; Index < GuardianClipCount; ++Index)
		{
			const FString Path = CenizaGuardianAssets::ClipPath(static_cast<EGuardianClip>(Index));
			Clips.Add(LoadPart<UAnimSequence>(*Path, Missing));
		}
		AnimInstance->SetClips(Clips);
	}

	UStaticMesh* SpikeShape = LoadPart<UStaticMesh>(CenizaGuardianAssets::SpikeMeshPath, Missing);
	const int32 SpikeCount = FMath::Clamp(Params.Spikes.Count, 0, MaxGuardianCount);
	for (int32 Index = 0; Index < SpikeCount; ++Index)
	{
		UStaticMeshComponent* Spike = MakeSpike();
		Spike->SetStaticMesh(SpikeShape);
		Spike->SetRelativeRotation(FRotator(0.0f, Index * SpikeTurnDegrees, 0.0f));
		Spikes.Add(Spike);
	}

	SweepMark = MakeMark(CenizaGuardianAssets::SweepMarkPath, Params.Sweep.Reach, MarkMaterials, Missing);
	ShardsMark = MakeMark(CenizaGuardianAssets::ShardsMarkPath, View.ShardMarkRadius, MarkMaterials, Missing);
	for (int32 Index = 0; Index < SpikeCount; ++Index)
	{
		SpikeMarks.Add(MakeMark(CenizaGuardianAssets::SpikeMarkPath, Params.Spikes.Radius, MarkMaterials, Missing));
	}
	if (MarkMaterials[0])
	{
		MarkMaterials[0]->SetScalarParameterValue(TEXT("HalfArc"), static_cast<float>(Params.Sweep.HalfArc));
	}
	if (MarkMaterials[1])
	{
		MarkMaterials[1]->SetScalarParameterValue(TEXT("HalfArc"), static_cast<float>(Params.Shards.Arc * 0.5));
		MarkMaterials[1]->SetScalarParameterValue(TEXT("Lanes"), static_cast<float>(Params.Shards.Count));
	}

	BreakSystem = LoadPart<UNiagaraSystem>(CenizaGuardianAssets::ArmorBreakPath, Missing);
	ReducedBreakSystem = LoadPart<UNiagaraSystem>(CenizaGuardianAssets::ReducedArmorBreakPath, Missing);
	return Missing;
}

UStaticMeshComponent* ACenizaGuardian::MakeSpike()
{
	UStaticMeshComponent* Spike = NewObject<UStaticMeshComponent>(this);
	Spike->SetupAttachment(Capsule);
	Spike->SetUsingAbsoluteLocation(true);
	Spike->SetUsingAbsoluteRotation(true);
	Spike->SetUsingAbsoluteScale(true);
	Spike->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Spike->SetGenerateOverlapEvents(false);
	Spike->SetReceivesDecals(false);
	Spike->SetVisibility(false);
	Spike->RegisterComponent();
	return Spike;
}

void ACenizaGuardian::LoadBodyMaterials(USkeletalMeshComponent& Mesh)
{
	for (int32 Slot = 0; Slot < Mesh.GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* Dynamic = Mesh.CreateAndSetMaterialInstanceDynamic(Slot))
		{
			Materials.Add(Dynamic);
		}
	}
	// The outline is the overlay of the mesh: it needs its own instance to follow the dissolve too.
	if (UMaterialInterface* Overlay = Mesh.GetOverlayMaterial())
	{
		if (UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Overlay, this))
		{
			Mesh.SetOverlayMaterial(Dynamic);
			Materials.Add(Dynamic);
		}
	}
}

void ACenizaGuardian::ReadClipLengths(FGuardianClipLengths& Out) const
{
	for (int32 Index = 0; Index < GuardianClipCount; ++Index)
	{
		const UAnimSequence* Clip = AnimInstance ? AnimInstance->GetClip(static_cast<EGuardianClip>(Index)) : nullptr;
		Out.Seconds[Index] = Clip ? Clip->GetPlayLength() : 0.0;
	}
}

double ACenizaGuardian::FloorAt(const FVector2D& At)
{
	double Ground = FloorZ;
	if (GetWorld() && GroundTrace.FindGround(*GetWorld(), At, FloorZ + FloorReachUp, FloorZ - FloorReachDown, Ground))
	{
		return Ground;
	}
	return FloorZ;
}

FVector ACenizaGuardian::GetCoreLocation() const
{
	return Body->DoesSocketExist(CoreSocket) ? Body->GetSocketLocation(CoreSocket) : GetActorLocation();
}

void ACenizaGuardian::Show(const FGuardian& Boss, const FGuardianPose& Pose, const FCenizaGuardianFrame& Frame)
{
	static const FName DissolveName(CenizaEnemyAssets::ParamDissolve);
	static const FName FlashName(CenizaEnemyAssets::ParamHitFlash);

	const EGuardianPhase Phase = Boss.GetPhase();
	const bool bGone = Phase == EGuardianPhase::Defeated;
	const ECollisionEnabled::Type Solid =
		bGone || Phase == EGuardianPhase::Dying ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics;
	if (Capsule->GetCollisionEnabled() != Solid)
	{
		Capsule->SetCollisionEnabled(Solid);
	}
	SetActorHiddenInGame(bGone);
	if (bGone)
	{
		return;
	}

	const double Alpha = FMath::Clamp(Frame.Alpha, 0.0, 1.0);
	const FVector2D At = FMath::Lerp(Boss.GetPreviousPosition(), Boss.GetPosition(), Alpha);
	const double Previous = Boss.GetPreviousYaw();
	const double Yaw = FMath::RadiansToDegrees(Previous + WrapAngle(Boss.GetYaw() - Previous) * Alpha);
	const FVector Ground(At.X, At.Y, FloorAt(At));
	SetActorLocationAndRotation(
		Ground + FVector(0.0, 0.0, HalfHeight), FRotator(0.0, Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);

	if (AnimInstance)
	{
		AnimInstance->SetFrame(Pose, Alpha);
	}
	// With the camera inside it (the player has just dashed through) only its shadow stays, and the character is seen.
	const bool bBodyOut = UpdateGuardianBodyHide(BodyHide, Frame.CameraAt - Ground, Frame.DeltaSeconds, View);
	const bool bArmorOn = IsGuardianArmorShown(Boss, View);
	Body->SetVisibility(!bBodyOut);
	Body->SetCastHiddenShadow(bBodyOut);
	Armor->SetVisibility(!bBodyOut && bArmorOn);
	Armor->SetCastHiddenShadow(bBodyOut && bArmorOn);
	SetScalar(Materials, CoreGlowName, static_cast<float>(GuardianCoreGlow(Boss, View)), GlowValue);
	SetScalar(Materials, DissolveName, static_cast<float>(GuardianDissolve(Boss, View)), DissolveValue);
	SetScalar(Materials, FlashName, static_cast<float>(Frame.HitFlash), FlashValue);
	ShowSpikes(Boss, Frame.bReduceMotion);
	ShowMarks(Boss, Ground, Yaw, Frame);
}

void ACenizaGuardian::ShowSpikes(const FGuardian& Boss, bool bGentle)
{
	const TConstArrayView<FVector2D> Points = Boss.GetSpikes();
	const double Rise = GuardianSpikeRise(Boss, View, bGentle);
	for (int32 Index = 0; Index < Spikes.Num(); ++Index)
	{
		UStaticMeshComponent* Spike = Spikes[Index];
		const bool bOut = Rise > 0.0 && Points.IsValidIndex(Index);
		Spike->SetVisibility(bOut);
		if (bOut)
		{
			const FVector2D& Point = Points[Index];
			Spike->SetWorldLocation(FVector(Point.X, Point.Y, FloorAt(Point) - (1.0 - Rise) * View.SpikeBuried));
		}
	}
}

void ACenizaGuardian::PlayArmorBreak(bool bStill)
{
	if (UNiagaraSystem* System = bStill ? ReducedBreakSystem : BreakSystem)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, GetCoreLocation(), GetActorRotation());
	}
}

bool ACenizaGuardian::IsArmorVisible() const
{
	return !IsHidden() && Armor->IsVisible();
}
