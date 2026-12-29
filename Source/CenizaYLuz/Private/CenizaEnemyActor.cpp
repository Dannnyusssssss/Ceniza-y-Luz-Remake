#include "CenizaEnemyActor.h"

#include "Animation/AnimSequence.h"
#include "CenizaCombatSubsystem.h"
#include "CenizaEnemyAnimInstance.h"
#include "CenizaEnemyAssets.h"
#include "CenizaFeedbackSubsystem.h"
#include "CenizaFixedStep.h"
#include "CenizaInputTuning.h"
#include "CenizaMovement.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NavigationSystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaEnemy, Log, All);

using namespace Ceniza;

namespace
{
	/** Custom stencil value that marks characters: the post-process contour skips them (the overlay draws the outline). */
	constexpr int32 EnemyStencilValue = 1;
	/** A change of a material parameter smaller than this is not worth sending. */
	constexpr float MaterialEpsilon = 1e-3f;
	/** The feet rest this far (cm) above the ground when the enemy is placed, so the capsule does not start inside the floor. */
	constexpr float PlacementLift = 2.0f;

	float SmoothStep(float X)
	{
		const float T = FMath::Clamp(X, 0.0f, 1.0f);
		return T * T * (3.0f - 2.0f * T);
	}
} // namespace

ACenizaEnemy::ACenizaEnemy()
{
	// The director calls StepLogic and UpdateFrame: the actor never ticks by itself.
	PrimaryActorTick.bCanEverTick = false;
	PrimaryActorTick.bStartWithTickEnabled = false;
	AutoPossessAI = EAutoPossessAI::Disabled;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// The logic sets the velocity every step, so the engine must not add friction, braking or a speed cap of its own.
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = false;
	Movement->bUseControllerDesiredRotation = false;
	// No controller drives an enemy: the movement must run its physics all the same.
	Movement->bRunPhysicsWithNoController = true;
	Movement->GroundFriction = 0.0f;
	Movement->BrakingDecelerationWalking = 0.0f;
	Movement->BrakingDecelerationFalling = 0.0f;
	Movement->BrakingFrictionFactor = 0.0f;
	Movement->MaxWalkSpeed = CenizaInputTuning::EngineSpeedCap;
	Movement->MaxAcceleration = 0.0f;

	// The pose comes from the animation instance (no Animation Blueprint): it draws what the animator says.
	USkeletalMeshComponent* Body = GetMesh();
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Body->SetAnimInstanceClass(UCenizaEnemyAnimInstance::StaticClass());
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetRenderCustomDepth(true);
	Body->SetCustomDepthStencilValue(EnemyStencilValue);
	Body->SetReceivesDecals(false);
}

bool ACenizaEnemy::Configure(const FCenizaEnemyDef& InDef, const FEnemyRules& InRules, double AnimFade)
{
	Def = InDef;
	Rules = InRules;
	bConfigured = false;
	const FName Kind = Def.Params.Name;

	USkeletalMesh* Shape = LoadObject<USkeletalMesh>(nullptr, *CenizaEnemyAssets::MeshPath(Kind));
	if (!Shape)
	{
		UE_LOG(LogCenizaEnemy, Error, TEXT("The mesh of %s was not found (%s): this enemy will not appear."), *Kind.ToString(),
			*CenizaEnemyAssets::MeshPath(Kind));
		return false;
	}
	TArray<UAnimSequence*> Clips;
	for (int32 Index = 0; Index < EnemyClipCount; ++Index)
	{
		const EEnemyClip Clip = static_cast<EEnemyClip>(Index);
		UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, *CenizaEnemyAssets::ClipPath(Kind, Clip));
		if (!Sequence)
		{
			UE_LOG(LogCenizaEnemy, Error, TEXT("The clip %s of %s was not found: that pose will be skipped."),
				CenizaEnemyAssets::ClipName(Clip), *Kind.ToString());
		}
		Clips.Add(Sequence);
	}

	USkeletalMeshComponent* Body = GetMesh();
	Body->SetSkeletalMesh(Shape);
	AnimInstance = Cast<UCenizaEnemyAnimInstance>(Body->GetAnimInstance());
	if (!AnimInstance)
	{
		UE_LOG(
			LogCenizaEnemy, Error, TEXT("%s: the animation instance could not be created: it stays in its rest pose."), *Kind.ToString());
	}
	else
	{
		AnimInstance->SetClips(Clips);
		AnimParams = FEnemyAnimParams();
		AnimParams.Fade = AnimFade;
		AnimInstance->ReadClipLengths(AnimParams);
	}

	// The origin of the mesh is at its feet; the capsule is as wide as the data says and as tall as the mesh.
	CapsuleHalfHeight = FMath::Max(static_cast<double>(Shape->GetBounds().BoxExtent.Z), Def.Params.Radius);
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->SetCapsuleSize(static_cast<float>(Def.Params.Radius), static_cast<float>(CapsuleHalfHeight));
	Body->SetRelativeLocation(FVector(0.0f, 0.0f, -static_cast<float>(CapsuleHalfHeight)));
	Body->SetRelativeRotation(FRotator(0.0f, CenizaInputTuning::CharacterMeshYawDegrees, 0.0f));
	LoadMaterials();

	if (const UGameInstance* Instance = GetGameInstance())
	{
		FeedbackSubsystem = Instance->GetSubsystem<UCenizaFeedbackSubsystem>();
		if (FeedbackSubsystem)
		{
			FlashDuration = FeedbackSubsystem->GetTuning().FlashDuration;
		}
	}

	// The NavMesh of the smallest configured agent that fits the body (radius), so the query finds exactly its data.
	NavAgent = FNavAgentProperties(static_cast<float>(Def.Params.Radius), static_cast<float>(CapsuleHalfHeight * 2.0));
	if (const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		const FNavDataConfig* Best = nullptr;
		for (const FNavDataConfig& Agent : Nav->GetSupportedAgents())
		{
			const bool bFits = Agent.AgentRadius >= Def.Params.Radius;
			if (bFits && (!Best || Agent.AgentRadius < Best->AgentRadius))
			{
				Best = &Agent;
			}
		}
		if (Best)
		{
			NavAgent = *Best;
		}
	}

	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	bConfigured = true;
	return true;
}

void ACenizaEnemy::LoadMaterials()
{
	Materials.Reset();
	USkeletalMeshComponent* Body = GetMesh();
	for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* Dynamic = Body->CreateAndSetMaterialInstanceDynamic(Slot))
		{
			Materials.Add(Dynamic);
		}
	}
	// The outline is the overlay of the mesh: it needs its own instance to follow the dissolve too.
	if (UMaterialInterface* Overlay = Body->GetOverlayMaterial())
	{
		if (UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Overlay, this))
		{
			Body->SetOverlayMaterial(Dynamic);
			Materials.Add(Dynamic);
		}
	}
	if (Materials.IsEmpty())
	{
		UE_LOG(LogCenizaEnemy, Warning, TEXT("%s has no materials to drive: no dissolve, no warning glow, no hit tint."),
			*Def.Params.Name.ToString());
	}
}

void ACenizaEnemy::SetMaterialScalar(FName Name, float Value)
{
	for (UMaterialInstanceDynamic* Material : Materials)
	{
		if (Material)
		{
			Material->SetScalarParameterValue(Name, Value);
		}
	}
}

void ACenizaEnemy::ApplyMaterialValues(float Dissolve, float WindupGlow, float HitFlash)
{
	static const FName DissolveName(CenizaEnemyAssets::ParamDissolve);
	static const FName GlowName(CenizaEnemyAssets::ParamWindupGlow);
	static const FName FlashName(CenizaEnemyAssets::ParamHitFlash);
	if (FMath::Abs(Dissolve - DissolveValue) > MaterialEpsilon || (Dissolve != DissolveValue && (Dissolve <= 0.0f || Dissolve >= 1.0f)))
	{
		DissolveValue = Dissolve;
		SetMaterialScalar(DissolveName, Dissolve);
	}
	if (FMath::Abs(WindupGlow - WindupGlowValue) > MaterialEpsilon ||
		(WindupGlow != WindupGlowValue && (WindupGlow <= 0.0f || WindupGlow >= 1.0f)))
	{
		WindupGlowValue = WindupGlow;
		SetMaterialScalar(GlowName, WindupGlow);
	}
	if (FMath::Abs(HitFlash - HitFlashValue) > MaterialEpsilon || (HitFlash != HitFlashValue && (HitFlash <= 0.0f || HitFlash >= 1.0f)))
	{
		HitFlashValue = HitFlash;
		SetMaterialScalar(FlashName, HitFlash);
	}
}

void ACenizaEnemy::SetBodyCollision(bool bOn)
{
	bBodyCollides = bOn;
	GetCapsuleComponent()->SetCollisionEnabled(bOn ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}

void ACenizaEnemy::Activate(int32 InId, const FVector& GroundLocation, double YawRadians, double HealthFactor, bool bRoaming, bool bRises)
{
	if (!bConfigured)
	{
		return;
	}
	const FVector Where = GroundLocation + FVector(0.0f, 0.0f, static_cast<float>(CapsuleHalfHeight) + PlacementLift);
	const FRotator Facing(0.0f, FMath::RadiansToDegrees(static_cast<float>(YawRadians)), 0.0f);
	SetActorLocationAndRotation(Where, Facing, false, nullptr, ETeleportType::TeleportPhysics);

	HitStop.Cancel();
	Logic.Spawn(InId, Def.Params, Rules, FVector2D(Where.X, Where.Y), YawRadians, bRoaming, HealthFactor);
	if (bRises)
	{
		Logic.Rise();
	}
	LastHealth = Logic.GetHealth();
	Animator.Reset(AnimParams, Logic.GetPhase() == EEnemyPhase::Spawning ? EEnemyClip::Spawn : EEnemyClip::Idle);
	ClearPath();
	FlashLeft = 0.0;
	bFlashing = false;
	DissolveValue = WindupGlowValue = HitFlashValue = -1.0f;

	bActive = true;
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	SetBodyCollision(true);
	GetMesh()->SetComponentTickEnabled(true);
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->SetComponentTickEnabled(true);
	Movement->Velocity = FVector::ZeroVector;
	Movement->SetMovementMode(MOVE_Walking);

	// First frame: still in the mist when it rises (Dissolve 1), so it does not show up whole for a moment.
	UpdateFrame(0.0f, 1.0);
}

void ACenizaEnemy::Deactivate()
{
	bActive = false;
	bFlashing = false;
	HitStop.Cancel();
	ClearPath();
	SetBodyCollision(false);
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->StopMovementImmediately();
	Movement->SetComponentTickEnabled(false);
	GetMesh()->SetComponentTickEnabled(false);
}

void ACenizaEnemy::Vanish()
{
	if (!bActive)
	{
		return;
	}
	HitStop.Cancel();
	ClearPath();
	Logic.Vanish();
	SetBodyCollision(false);
	GetCharacterMovement()->Velocity = FVector::ZeroVector;
}

FVector ACenizaEnemy::GetMuzzleLocation() const
{
	const FName Bone(CenizaEnemyAssets::MuzzleBoneName);
	if (GetMesh()->GetBoneIndex(Bone) != INDEX_NONE)
	{
		return GetMesh()->GetSocketLocation(Bone);
	}
	return GetActorLocation();
}

void ACenizaEnemy::StepLogic(const FEnemyContext& Context, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events, FEnemyOutput& Out)
{
	Out = FEnemyOutput();
	if (!bActive)
	{
		return;
	}
	if (HitStop.IsActive())
	{
		// Frozen by the blow it took: no step, no animation, no walking (the push it took waits too).
		GetCharacterMovement()->Velocity = FVector::ZeroVector;
		return;
	}
	const FVector Location = GetActorLocation();
	Logic.SetPosition(FVector2D(Location.X, Location.Y));
	// Only this body knows what floor it can leap to.
	FEnemyContext Mine = Context;
	Mine.Ground = this;
	Logic.Step(FixedStepSeconds, Mine, Rng, StepIndex, Events, Out);
	if (Out.bStrike && IsPlayerCovered(Context))
	{
		// Not landed: the attack can still reach the player if a clear line opens before it ends.
		Out.bStrike = false;
	}
	if (Out.bNearMiss)
	{
		// The same cover, seen from where the roll started.
		FEnemyContext AtOrigin = Context;
		AtOrigin.PlayerPos = Context.DodgeOrigin;
		Out.bNearMiss = !IsPlayerCovered(AtOrigin);
	}
	Animator.Step(FixedStepSeconds, Logic.GetPhase(), Logic.GetMoveVelocity().Size());

	// A fading enemy no longer blocks anyone.
	if (bBodyCollides && !Logic.IsAlive())
	{
		SetBodyCollision(false);
	}
	// The room of the boss is closed to everyone but those it called.
	ApplyVelocity(Context.PlayerPos, Logic.IsSummoned() ? FBox2D(ForceInit) : Context.ClosedRoom);
}

bool ACenizaEnemy::IsPlayerCovered(const FEnemyContext& Context) const
{
	UCenizaCombatSubsystem* Combat = GetWorld()->GetSubsystem<UCenizaCombatSubsystem>();
	const FVector Feet = GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	return Combat && Combat->IsBlowCovered(Feet, Context.PlayerPos, Context.PlayerRadius);
}

void ACenizaEnemy::RequestHitStop(const FHitStopParams& Params, bool bReduceMotion, int64 StepIndex)
{
	HitStop.RequestHit(Params, bReduceMotion, StepIndex);
}

float ACenizaEnemy::ComputeDissolve() const
{
	// "Reduce motion" and "Reduce flashing": the fade is shorter and eased, so nothing sweeps or flickers across the screen.
	const bool bReduced = FeedbackSubsystem && (FeedbackSubsystem->IsReduceMotion() || FeedbackSubsystem->IsReduceFlashing());
	const double Share = bReduced ? FMath::Max(Rules.ReducedFadeShare, 0.05) : 1.0;
	const EEnemyPhase Phase = Logic.GetPhase();
	if (Phase == EEnemyPhase::Spawning)
	{
		const double Length = Rules.SpawnTime * Share;
		const float Progress = Length > 0.0 ? static_cast<float>(FMath::Min(Logic.GetPhaseTime() / Length, 1.0)) : 1.0f;
		return 1.0f - (bReduced ? SmoothStep(Progress) : Progress);
	}
	if (Phase == EEnemyPhase::Dying || Phase == EEnemyPhase::Dead)
	{
		const float Progress = static_cast<float>(FMath::Min(Logic.GetDissolveProgress() / Share, 1.0));
		return bReduced ? SmoothStep(Progress) : Progress;
	}
	return 0.0f;
}

void ACenizaEnemy::StartFlash()
{
	// Every flash goes through the limiter: at most 3 a second, none with "Reduce flashing".
	if (!FeedbackSubsystem || !(FlashDuration > 0.0) || !FeedbackSubsystem->AuthorizeFlash())
	{
		return;
	}
	FlashLeft = FlashDuration;
	bFlashing = true;
}

void ACenizaEnemy::UpdateFlash(float DeltaSeconds)
{
	if (!bFlashing)
	{
		return;
	}
	FlashLeft -= DeltaSeconds;
	if (FlashLeft <= 0.0)
	{
		bFlashing = false;
		FlashLeft = 0.0;
	}
}

void ACenizaEnemy::UpdateFrame(float DeltaSeconds, double Alpha)
{
	if (!bActive)
	{
		return;
	}
	HitStop.Advance(DeltaSeconds);
	// Frozen: the picture stays where the last step left it.
	if (HitStop.IsActive())
	{
		Alpha = 1.0;
	}
	// Facing: between the previous step and the last one.
	const double Previous = Logic.GetPreviousYaw();
	const double Yaw = Previous + WrapAngle(Logic.GetYaw() - Previous) * FMath::Clamp(Alpha, 0.0, 1.0);
	SetActorRotation(FRotator(0.0f, FMath::RadiansToDegrees(static_cast<float>(Yaw)), 0.0f), ETeleportType::TeleportPhysics);

	if (AnimInstance)
	{
		AnimInstance->SetFrame(Animator.GetPose(), Alpha);
	}

	// A blow that took health starts the tint.
	if (Logic.GetHealth() < LastHealth)
	{
		StartFlash();
	}
	LastHealth = Logic.GetHealth();
	UpdateFlash(DeltaSeconds);

	const float Flash = bFlashing && FlashDuration > 0.0 ? static_cast<float>(FlashLeft / FlashDuration) : 0.0f;
	ApplyMaterialValues(ComputeDissolve(), static_cast<float>(Logic.GetWindupProgress()), Flash);
}
