#include "CenizaPlayerCharacter.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "CenizaCharacterAssets.h"
#include "CenizaCombatSubsystem.h"
#include "CenizaFeedbackSubsystem.h"
#include "CenizaInputTuning.h"
#include "CenizaSessionSubsystem.h"
#include "CenizaSettingsSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaPlayer, Log, All);

using namespace Ceniza;

namespace
{
	/** Index of each locomotion state in the clip array. */
	int32 ClipIndex(ELocomotion Locomotion)
	{
		return static_cast<int32>(Locomotion);
	}

	/** Idle, Walk, Run, Dodge, Attack1, Attack2, Attack3. */
	constexpr int32 LocomotionCount = 7;
	/** Events the logic can report in one step; reserved up front so the hot path never allocates. */
	constexpr int32 EventReserve = 8;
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

	FaceMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Face"));
	FaceMesh->SetupAttachment(GetMesh());
	FaceMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	GetMesh()->SetRelativeRotation(FRotator(0.0f, CenizaInputTuning::ProvisionalMeshYawDegrees, 0.0f));

	Events.Reserve(EventReserve);
	Clips.SetNum(LocomotionCount);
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

	// Resize around the feet: the character does not sink into the ground or hang above it.
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float HeightChange = Tuning.CapsuleHalfHeight - Capsule->GetUnscaledCapsuleHalfHeight();
	Capsule->SetCapsuleSize(Tuning.CapsuleRadius, Tuning.CapsuleHalfHeight);
	AddActorWorldOffset(FVector(0.0f, 0.0f, HeightChange));
	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -Tuning.CapsuleHalfHeight));
	CameraArm->SetRelativeLocation(FVector(0.0f, 0.0f, Tuning.CameraTargetHeight - Tuning.CapsuleHalfHeight));
	CameraTraceParams = FCollisionQueryParams(SCENE_QUERY_STAT(CenizaCamera), false, this);

	LoadCharacterAssets();

	const double StartYaw = FMath::DegreesToRadians(GetActorRotation().Yaw);
	Motion.Reset(StartYaw);
	Rig = MakeCameraRig(StartYaw, Tuning.Camera);
	LastAppliedYaw = GetActorRotation().Yaw;

	if (UGameInstance* Instance = GetGameInstance())
	{
		SettingsSubsystem = Instance->GetSubsystem<UCenizaSettingsSubsystem>();
		FeedbackSubsystem = Instance->GetSubsystem<UCenizaFeedbackSubsystem>();
	}
	CombatSubsystem = GetWorld()->GetSubsystem<UCenizaCombatSubsystem>();
	if (SettingsSubsystem)
	{
		ApplySettings(SettingsSubsystem->GetSettings());
		SettingsHandle = SettingsSubsystem->OnSettingsChanged.AddUObject(this, &ACenizaPlayerCharacter::OnSettingsChanged);
	}
	ApplyCameraRig();
	SetLocomotion(ELocomotion::Idle, false);
	bReady = true;
}

void ACenizaPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (SettingsSubsystem && SettingsHandle.IsValid())
	{
		SettingsSubsystem->OnSettingsChanged.Remove(SettingsHandle);
		SettingsHandle.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

void ACenizaPlayerCharacter::LoadCharacterAssets()
{
	FName Id(CenizaCharacterAssets::DefaultCharacterId);
	if (const UGameInstance* Instance = GetGameInstance())
	{
		if (const UCenizaSessionSubsystem* Session = Instance->GetSubsystem<UCenizaSessionSubsystem>())
		{
			Id = Session->GetCharacterId();
		}
	}
	CharacterId = Id;
	const FCenizaCharacterAssetPaths Paths = CenizaCharacterAssets::MakePaths(Id);

	USkeletalMesh* Body = LoadObject<USkeletalMesh>(nullptr, *Paths.Body);
	USkeletalMesh* Face = LoadObject<USkeletalMesh>(nullptr, *Paths.Face);
	if (!Body)
	{
		UE_LOG(LogCenizaPlayer, Error, TEXT("Character %s: body mesh not found (%s)."), *Id.ToString(), *Paths.Body);
		return;
	}
	GetMesh()->SetSkeletalMesh(Body);
	if (Face)
	{
		FaceMesh->SetSkeletalMesh(Face);
		FaceMesh->SetLeaderPoseComponent(GetMesh());
	}
	else
	{
		UE_LOG(LogCenizaPlayer, Warning, TEXT("Character %s: face mesh not found (%s)."), *Id.ToString(), *Paths.Face);
	}

	const FString* const ClipPaths[LocomotionCount] = {
		&Paths.Idle, &Paths.Walk, &Paths.Run, &Paths.Dodge, &Paths.Attack1, &Paths.Attack2, &Paths.Attack3};
	for (int32 Index = 0; Index < LocomotionCount; ++Index)
	{
		Clips[Index] = LoadObject<UAnimSequence>(nullptr, **ClipPaths[Index]);
		if (!Clips[Index])
		{
			UE_LOG(LogCenizaPlayer, Warning, TEXT("Character %s: animation not found (%s)."), *Id.ToString(), **ClipPaths[Index]);
		}
	}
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

	// The one place where the logic advances: whole 60 Hz steps, whatever the frame rate.
	const FFixedStepResult Result = Stepper.Advance(DeltaSeconds);
	for (int32 Step = 0; Step < Result.Steps; ++Step)
	{
		RunLogicStep();
	}
	if (Result.Steps > 0)
	{
		UpdateCameraDistance(Result.Steps * FixedStepSeconds);
		SetLocomotion(Motion.GetLocomotion(Tuning.Player), Motion.GetCombo().GetSwingId() != AnimatedSwing);
	}
	ApplyFacing(Result.Alpha);
	UpdateShake(DeltaSeconds);
}

void ACenizaPlayerCharacter::RunLogicStep()
{
	FPlayerIntent Intent;
	Intent.Move = MoveInput;
	Intent.bWalk = bWalkHeld;
	Intent.bDodge = bDodgeQueued;
	Intent.bAttack = bAttackQueued;
	bDodgeQueued = false;
	bAttackQueued = false;

	Events.Reset();
	Motion.Step(Intent, Rig.Yaw, Tuning.Player, ++StepCounter, Events);
	if (Motion.GetCombo().IsHitWindowOpen())
	{
		ResolveSwing();
	}

	// The engine moves the capsule with this velocity (and slides it along walls and floors).
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const FVector2D Velocity = Motion.GetVelocity();
	Movement->Velocity.X = Velocity.X;
	Movement->Velocity.Y = Velocity.Y;
}

void ACenizaPlayerCharacter::UpdateCameraDistance(double Dt)
{
	UWorld* World = GetWorld();
	const FVector Start = CameraArm->GetComponentLocation();
	const FVector Back = CameraBackDirection(Rig);
	const double Reach = Tuning.Camera.Distance + Tuning.Camera.CollisionMargin;

	FHitResult Hit;
	const bool bHit = World->SweepSingleByChannel(Hit, Start, Start + Back * Reach, FQuat::Identity, ECC_Camera,
		FCollisionShape::MakeSphere(Tuning.CameraProbeRadius), CameraTraceParams);
	Ceniza::UpdateCameraDistance(Rig, bHit ? static_cast<double>(Hit.Distance) : NoObstacle, Dt, Tuning.Camera);
	CameraArm->TargetArmLength = static_cast<float>(Rig.Distance);
}

void ACenizaPlayerCharacter::ApplyLook(double RightRadians, double UpRadians)
{
	Ceniza::ApplyLook(Rig, RightRadians, UpRadians, LookSettings, Tuning.Camera);
	ApplyCameraRig();
}

void ACenizaPlayerCharacter::ApplyCameraRig()
{
	// The arm points from the camera to the target; a camera above the target looks down, so the arm pitches down.
	CameraArm->SetWorldRotation(FRotator(-FMath::RadiansToDegrees(Rig.Pitch), FMath::RadiansToDegrees(Rig.Yaw), 0.0));
	CameraArm->TargetArmLength = static_cast<float>(Rig.Distance);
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

void ACenizaPlayerCharacter::SetLocomotion(ELocomotion Locomotion, bool bRestart)
{
	const bool bAttack = Locomotion >= ELocomotion::Attack1;
	if (bAnimationStarted && Locomotion == CurrentLocomotion && !(bAttack && bRestart))
	{
		return;
	}
	UAnimSequence* Clip = Clips[ClipIndex(Locomotion)];
	if (!Clip)
	{
		return;
	}
	CurrentLocomotion = Locomotion;
	bAnimationStarted = true;
	if (bAttack)
	{
		AnimatedSwing = Motion.GetCombo().GetSwingId();
	}

	// Rolls and swings play once, as long as the logic says (whatever the clip's own length); the rest loop.
	double Duration = 0.0;
	if (Locomotion == ELocomotion::Dodge)
	{
		Duration = Tuning.Player.Dodge.Duration;
	}
	else if (bAttack)
	{
		Duration = Tuning.Player.Combo.Steps[static_cast<int32>(Locomotion) - static_cast<int32>(ELocomotion::Attack1)].Duration;
	}
	GetMesh()->PlayAnimation(Clip, Duration <= 0.0);
	GetMesh()->SetPlayRate(Duration > 0.0 ? static_cast<float>(Clip->GetPlayLength() / Duration) : 1.0f);
}

void ACenizaPlayerCharacter::ClearHeldInput()
{
	MoveInput = FVector2D::ZeroVector;
	bWalkHeld = false;
}
