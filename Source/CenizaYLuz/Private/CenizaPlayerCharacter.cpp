#include "CenizaPlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "CenizaAnimInstance.h"
#include "CenizaBalanceReader.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaCombatSubsystem.h"
#include "CenizaEnemyData.h"
#include "CenizaFeedbackSubsystem.h"
#include "CenizaInputTuning.h"
#include "CenizaProgress.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTravelSubsystem.h"
#include "CenizaZoneSubsystem.h"
#include "CenizaBossSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaPlayer, Log, All);

using namespace Ceniza;

namespace
{
	/** Events the logic can report in one step; reserved up front so the hot path never allocates. */
	constexpr int32 EventReserve = 8;
	/** Custom stencil value that marks characters: the post-process contour skips them (their own hull draws the outline). */
	constexpr int32 CharacterStencilValue = 1;
} // namespace

ACenizaPlayerCharacter::ACenizaPlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// Nothing rotates the character or the camera by itself: the logic decides the facing, the player the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// The capsule and the mesh height come from the data (Player.CapsuleHalfHeight) when the level starts.

	// The logic sets the velocity every step, so the engine must not add friction, braking or a speed cap of its own.
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = false;
	Movement->bUseControllerDesiredRotation = false;
	Movement->GroundFriction = 0.0f;
	Movement->BrakingDecelerationWalking = 0.0f;
	Movement->BrakingDecelerationFalling = 0.0f;
	Movement->BrakingFrictionFactor = 0.0f;
	Movement->MaxWalkSpeed = CenizaInputTuning::EngineSpeedCap;
	Movement->MaxAcceleration = 0.0f;

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(GetCapsuleComponent());
	CameraArm->bUsePawnControlRotation = false;
	CameraArm->bInheritPitch = false;
	CameraArm->bInheritYaw = false;
	CameraArm->bInheritRoll = false;
	CameraArm->bDoCollisionTest = false;
	CameraArm->bEnableCameraLag = false;
	CameraArm->bEnableCameraRotationLag = false;
	CameraArm->SetUsingAbsoluteRotation(true);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;

	BladeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Blade"));
	// It attaches to the bone once the mesh is set (LoadBlade); until then it hangs from the mesh component.
	BladeMesh->SetupAttachment(GetMesh());
	BladeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BladeMesh->SetGenerateOverlapEvents(false);
	BladeMesh->SetRenderCustomDepth(true);
	BladeMesh->SetCustomDepthStencilValue(CharacterStencilValue);
	// Hidden from its own camera when that one is inside the body, the character keeps casting its shadow.
	BladeMesh->bCastHiddenShadow = true;
	GetMesh()->bCastHiddenShadow = true;

	// The mark over the locked enemy lives in the world, not on the character: its position is set from the enemy's.
	LockMarker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LockMarker"));
	LockMarker->SetupAttachment(GetCapsuleComponent());
	LockMarker->SetUsingAbsoluteLocation(true);
	LockMarker->SetUsingAbsoluteRotation(true);
	LockMarker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LockMarker->SetGenerateOverlapEvents(false);
	LockMarker->SetCastShadow(false);
	LockMarker->SetVisibility(false);

	// The pose comes from the animation instance (no Animation Blueprint): it draws what the selector says.
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	GetMesh()->SetAnimInstanceClass(UCenizaAnimInstance::StaticClass());
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	GetMesh()->SetRelativeRotation(FRotator(0.0f, CenizaInputTuning::CharacterMeshYawDegrees, 0.0f));
	GetMesh()->SetRenderCustomDepth(true);
	GetMesh()->SetCustomDepthStencilValue(CharacterStencilValue);
	// The warnings painted on the ground (the boss) are not painted on the feet.
	GetMesh()->SetReceivesDecals(false);
	BladeMesh->SetReceivesDecals(false);

	Events.Reserve(EventReserve);
}

void ACenizaPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (!CenizaBalance::LoadPlayerTuning(Tuning))
	{
		UE_LOG(LogCenizaPlayer, Error, TEXT("The player's numbers could not be read from DT_Balance: the character stays still."));
		SetActorTickEnabled(false);
		return;
	}

	if (!CenizaBalance::LoadAnimTuning(AnimTuning))
	{
		// Without the numbers the animation still plays, with cuts instead of fades and the face without blinks.
		UE_LOG(LogCenizaPlayer, Error, TEXT("The animation numbers could not be read from DT_Balance: no fades, no blinks."));
	}

	// Resize around the feet: the character does not sink into the ground or hang above it.
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float HeightChange = Tuning.CapsuleHalfHeight - Capsule->GetUnscaledCapsuleHalfHeight();
	Capsule->SetCapsuleSize(Tuning.CapsuleRadius, Tuning.CapsuleHalfHeight);
	AddActorWorldOffset(FVector(0.0f, 0.0f, HeightChange));
	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -Tuning.CapsuleHalfHeight));
	CameraArm->SetRelativeLocation(FVector(0.0f, 0.0f, Tuning.CameraTargetHeight - Tuning.CapsuleHalfHeight));
	CameraTraceParams = FCollisionQueryParams(SCENE_QUERY_STAT(CenizaCamera), false, this);

	LoadCharacterAssets();

	// Health, the lock and the mark over the target: numbers from the data, blows from the arena.
	CenizaBalance::LoadHealthTuning(HealthTuning);
	Health.Reset(HealthTuning.Params);
	if (!CenizaEnemyData::LoadLockParams(CenizaBalance::LoadBalanceTable(), LockParams))
	{
		UE_LOG(LogCenizaPlayer, Error, TEXT("The lock-on numbers could not be read from DT_Balance: the target lock stays off."));
	}
	CenizaBalance::LoadLockMarkerTuning(LockMarkerTuning);
	LoadLockMarker();
	StartTransform = GetActorTransform();

	const double StartYaw = FMath::DegreesToRadians(GetActorRotation().Yaw);
	Motion.Reset(StartYaw);
	Rig = MakeCameraRig(StartYaw, Tuning.Camera);
	LastAppliedYaw = GetActorRotation().Yaw;

	if (UGameInstance* Instance = GetGameInstance())
	{
		SettingsSubsystem = Instance->GetSubsystem<UCenizaSettingsSubsystem>();
		FeedbackSubsystem = Instance->GetSubsystem<UCenizaFeedbackSubsystem>();
		TravelSubsystem = Instance->GetSubsystem<UCenizaTravelSubsystem>();
	}
	CombatSubsystem = GetWorld()->GetSubsystem<UCenizaCombatSubsystem>();
	ZoneSubsystem = GetWorld()->GetSubsystem<UCenizaZoneSubsystem>();
	BossSubsystem = GetWorld()->GetSubsystem<UCenizaBossSubsystem>();
	BindToArena();
	LoadKit();
	Events.Reserve(EventReserve);
	SideEvents.Reserve(EventReserve);
	LockCandidates.Reserve(EventReserve * 2);
	if (SettingsSubsystem)
	{
		ApplySettings(SettingsSubsystem->GetSettings());
		SettingsHandle = SettingsSubsystem->OnSettingsChanged.AddUObject(this, &ACenizaPlayerCharacter::OnSettingsChanged);
	}
	ApplyCameraRig();
	// The animation reads what the logic did this frame: the actor ticks first.
	GetMesh()->AddTickPrerequisiteActor(this);
	AnimSelector.Reset();
	Face.Reset();
	StepAnimation();
	ApplyAnimationFrame(1.0);
	bReady = true;
}

void ACenizaPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindFromArena();
	if (SettingsSubsystem && SettingsHandle.IsValid())
	{
		SettingsSubsystem->OnSettingsChanged.Remove(SettingsHandle);
		SettingsHandle.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

void ACenizaPlayerCharacter::ApplySettings(const FSettings& Settings)
{
	LookSettings.Sensitivity = Settings.Sensitivity;
	LookSettings.bInvertX = Settings.bInvertX;
	LookSettings.bInvertY = Settings.bInvertY;
	Camera->SetFieldOfView(Settings.FieldOfView);
	if (Settings.bReduceMotion)
	{
		// "Reduce motion" on: a shake in progress stops and the camera is back on its arm.
		Shake.Cancel();
		Camera->SetRelativeLocation(FVector::ZeroVector);
	}
}

void ACenizaPlayerCharacter::OnSettingsChanged(const FSettings& Settings)
{
	ApplySettings(Settings);
}

void ACenizaPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bReady)
	{
		return;
	}

	// A blow that landed freezes the player (and the enemy it hit) for a moment: no steps while it lasts, in real time.
	PlayerHitStop.Advance(DeltaSeconds);
	if (PlayerHitStop.IsActive())
	{
		GetCharacterMovement()->Velocity.X = 0.0f;
		GetCharacterMovement()->Velocity.Y = 0.0f;
		// A still body asked to be still says nothing about walls.
		AskedVelocity = FVector2D::ZeroVector;
		ApplyAnimationFrame(1.0);
		UpdateShake(DeltaSeconds);
		UpdateLockMarker(DeltaSeconds);
		// The player may still turn the camera while the blow is frozen.
		UpdateCamera(0.0);
		UpdateCameraBodyHide(DeltaSeconds);
		return;
	}

	// The one place where the logic advances: whole 60 Hz steps, whatever the frame rate.
	const FFixedStepResult Result = Stepper.Advance(DeltaSeconds);
	if (Result.Steps > 0)
	{
		// Before the steps overwrite it, the velocity of the movement component is how the body really moved.
		const FVector Moved = GetCharacterMovement()->Velocity;
		BodyBlock.Observe(AskedVelocity.Size(), FVector2D(Moved.X, Moved.Y).Size(), Tuning.Player.Movement.WalkSpeed * IdleSpeedFraction);
	}
	for (int32 Step = 0; Step < Result.Steps; ++Step)
	{
		RunLogicStep();
		if (PlayerHitStop.IsActive())
		{
			break;
		}
	}
	ShowDash(Result.Alpha);
	if (ZoneSubsystem)
	{
		ZoneSubsystem->ShowShots(Result.Alpha);
	}
	// Every frame, so a turn of the camera is never drawn inside a wall; it only moves back out as the steps go by.
	UpdateCamera(Result.Steps * FixedStepSeconds);
	UpdateCameraBodyHide(DeltaSeconds);
	if (Result.Steps > 0)
	{
		CurrentLocomotion = Motion.GetLocomotion(Tuning.Player);
	}
	ApplyFacing(Result.Alpha);
	ApplyAnimationFrame(Result.Alpha);
	UpdateShake(DeltaSeconds);
	UpdateLockMarker(DeltaSeconds);
}

void ACenizaPlayerCharacter::RunLogicStep()
{
	FPlayerIntent Intent;
	Intent.Move = MoveInput;
	Intent.bWalk = bWalkHeld;
	Intent.bDodge = bDodgeQueued;
	Intent.bAttack = bAttackQueued && bArmed;
	Intent.bAttackHeld = bAttackHeld && bArmed;
	const bool bTravelling = IsTravelLocked();
	const bool bPulse = bPulseQueued && !Health.IsDefeated() && !bTravelling;
	const bool bDash = bDashQueued && !Health.IsDefeated() && !bTravelling;
	bDodgeQueued = false;
	bAttackQueued = false;
	bPulseQueued = false;
	bDashQueued = false;
	if (Health.IsDefeated() || bTravelling)
	{
		// Down, or on the way to another zone: nothing the player presses counts.
		Intent = FPlayerIntent();
	}

	Events.Reset();
	++StepCounter;
	PulseAge += FixedStepSeconds;
	StepKit();
	if (bTravelling)
	{
		StepScriptedWalk(Intent);
	}
	else
	{
		StepLock(Intent);
	}
	if (bDashMoving)
	{
		// Carried by the Dash: neither walking, rolling nor swinging.
		Intent = FPlayerIntent();
	}
	Motion.Step(Intent, Rig.Yaw, Tuning.Player, StepCounter, Events);
	if (Events.ContainsByPredicate([](const FLogicEvent& Event) { return Event.Type == ELogicEventType::DodgeStarted; }))
	{
		// The body has not moved yet: this is where the roll starts.
		Kit.NotifyDodgeStarted(FVector2D(GetActorLocation()));
	}
	StepAbility(bPulse, bDash);
	if (Motion.GetCombo().IsHitWindowOpen())
	{
		ResolveSwing();
	}
	StepHealth();
	StepAnimation();

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (bDashMoving || StepCrackGuard())
	{
		Movement->Velocity = FVector::ZeroVector;
		AskedVelocity = FVector2D::ZeroVector;
		return;
	}
	// The engine moves the capsule with this velocity (and slides it along walls and floors); a blow taken pushes on top of it.
	// Cracks and deep water are shut to the walk, the roll and the push alike.
	const FVector2D Push = bTravelling ? FVector2D::ZeroVector : Health.GetKnockbackVelocity(HealthTuning.Params);
	const FVector2D Wanted = Motion.GetVelocity() + Push;
	const FVector Location = GetActorLocation();
	const FVector2D Velocity = ZoneSubsystem ? ZoneSubsystem->FilterWalk(FVector2D(Location.X, Location.Y), Wanted) : Wanted;
	Movement->Velocity.X = Velocity.X;
	Movement->Velocity.Y = Velocity.Y;
	// What was wanted: held back at an edge, the legs stop as against a wall.
	AskedVelocity = Wanted;
}

void ACenizaPlayerCharacter::ApplyFacing(double Alpha)
{
	const float Yaw = static_cast<float>(FMath::RadiansToDegrees(Motion.GetInterpolatedYaw(Alpha)));
	if (Yaw != LastAppliedYaw)
	{
		LastAppliedYaw = Yaw;
		SetActorRotation(FRotator(0.0f, Yaw, 0.0f));
	}
}

void ACenizaPlayerCharacter::ApplyAdventureGear(const FProgress& Progress, const FGameCatalog& Catalog)
{
	Motion.GetMutableDodge().SetCooldownFactor(DodgeCooldownFactor(Progress, Catalog));
	BladeDamageFactor = TempleDamageFactor(Progress, Catalog);
	// Equipping in a fight gives nothing: the kit keeps the charges held (FPulseCharges::SetParams).
	Kit.SetParams(CombatKitFor(Progress, Catalog));
	BreakBonus = BreakBonusFor(Progress, Catalog);
	bArmed = Progress.HasFlag(StoryFlags::BladeTaken);
	BladeMesh->SetVisibility(bArmed);
}

void ACenizaPlayerCharacter::PlaceAt(const FVector& Location, double YawDegrees, bool bTurnCamera)
{
	EndDashMove(true);
	ScriptSeconds = 0.0;
	const FRotator Facing(0.0, YawDegrees, 0.0);
	StartTransform = FTransform(Facing, Location, GetActorScale3D());
	SetActorLocationAndRotation(Location, Facing, false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->Velocity = FVector::ZeroVector;
	AskedVelocity = FVector2D::ZeroVector;
	BodyBlock.Reset();
	const double Yaw = FMath::DegreesToRadians(YawDegrees);
	Motion.Reset(Yaw);
	// Arriving somewhere: full charges and no counter. The swings count from the start again.
	Kit.Reset();
	LastAppliedYaw = static_cast<float>(YawDegrees);
	if (bTurnCamera)
	{
		// Only as the level starts: afterwards the camera turns when the player turns it, never by itself.
		Rig = MakeCameraRig(Yaw, Tuning.Camera);
		ApplyCameraRig();
	}
}

void ACenizaPlayerCharacter::ClearHeldInput()
{
	MoveInput = FVector2D::ZeroVector;
	bWalkHeld = false;
	bAttackHeld = false;
}
