#include "CenizaPlayerCharacter.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "CenizaAnimInstance.h"
#include "CenizaBalanceReader.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaCharacterAssets.h"
#include "CenizaCombatSubsystem.h"
#include "CenizaEnemyData.h"
#include "CenizaFeedbackSubsystem.h"
#include "CenizaInputTuning.h"
#include "CenizaProgress.h"
#include "CenizaSessionSubsystem.h"
#include "CenizaSettingsSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaPlayer, Log, All);

using namespace Ceniza;

namespace
{
	/** Events the logic can report in one step; reserved up front so the hot path never allocates. */
	constexpr int32 EventReserve = 8;
	/** Custom stencil value that marks characters: the post-process contour skips them (their own hull draws the outline). */
	constexpr int32 CharacterStencilValue = 1;
	/** Scalar parameter of the face material that picks the expression (0 neutral, 1 blink, 2 effort). */
	constexpr const TCHAR* ExpressionParameterName = TEXT("Expression");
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
	}
	CombatSubsystem = GetWorld()->GetSubsystem<UCenizaCombatSubsystem>();
	BindToArena();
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
	if (!Body)
	{
		UE_LOG(LogCenizaPlayer, Error, TEXT("Character %s: mesh not found (%s)."), *Id.ToString(), *Paths.Body);
		return;
	}
	GetMesh()->SetSkeletalMesh(Body);
	// The twins differ in height: the data scales the mesh around the feet (the capsule is the same).
	GetMesh()->SetRelativeScale3D(FVector(CenizaCharacterAssets::LoadHeightScale(Id)));

	// The face has a material of its own, so its expression changes without touching the body's.
	const int32 FaceSlot = GetMesh()->GetMaterialIndex(FName(CenizaCharacterAssets::FaceSlotName));
	if (FaceSlot != INDEX_NONE)
	{
		FaceMaterial = GetMesh()->CreateAndSetMaterialInstanceDynamic(FaceSlot);
	}
	if (!FaceMaterial)
	{
		UE_LOG(LogCenizaPlayer, Warning, TEXT("Character %s: no material in the slot %s: the face stays neutral."), *Id.ToString(),
			CenizaCharacterAssets::FaceSlotName);
	}

	LoadBlade(Paths, Id);
	LoadClips();
}

void ACenizaPlayerCharacter::LoadBlade(const FCenizaCharacterAssetPaths& Paths, FName Id)
{
	UStaticMesh* Blade = LoadObject<UStaticMesh>(nullptr, *Paths.Blade);
	if (!Blade)
	{
		UE_LOG(LogCenizaPlayer, Warning, TEXT("Character %s: the Blade's mesh was not found (%s)."), *Id.ToString(), *Paths.Blade);
		return;
	}
	BladeMesh->SetStaticMesh(Blade);
	// The Blade's colours are the character's: their own materials in the two slots.
	UMaterialInterface* const BladeMaterial = LoadObject<UMaterialInterface>(nullptr, *Paths.BladeMaterial);
	UMaterialInterface* const HiltMaterial = LoadObject<UMaterialInterface>(nullptr, *Paths.HiltMaterial);
	if (BladeMaterial)
	{
		BladeMesh->SetMaterialByName(FName(CenizaCharacterAssets::BladeSlotName), BladeMaterial);
	}
	if (HiltMaterial)
	{
		BladeMesh->SetMaterialByName(FName(CenizaCharacterAssets::HiltSlotName), HiltMaterial);
	}
	if (!BladeMaterial || !HiltMaterial)
	{
		UE_LOG(LogCenizaPlayer, Warning, TEXT("Character %s: Blade materials missing (%s, %s)."), *Id.ToString(), *Paths.BladeMaterial,
			*Paths.HiltMaterial);
	}
	// On the socket of the right hand with no offset (the socket's own transform places it), scaled with the mesh.
	BladeMesh->AttachToComponent(
		GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, FName(CenizaCharacterAssets::BladeBoneName));
}

void ACenizaPlayerCharacter::LoadClips()
{
	TArray<UAnimSequence*> Clips;
	for (int32 Index = 0; Index < AnimClipCount; ++Index)
	{
		const FString Path = CenizaCharacterAssets::ClipPath(static_cast<EAnimClip>(Index));
		UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, *Path);
		if (!Clip)
		{
			UE_LOG(LogCenizaPlayer, Warning, TEXT("Animation not found (%s): that clip is skipped."), *Path);
		}
		Clips.Add(Clip);
	}
	AnimInstance = Cast<UCenizaAnimInstance>(GetMesh()->GetAnimInstance());
	if (!AnimInstance)
	{
		UE_LOG(LogCenizaPlayer, Error, TEXT("The mesh has no animation instance: the character stays in its reference pose."));
		return;
	}
	AnimInstance->SetClips(Clips);
	AnimInstance->ReadClipLengths(AnimTuning.Anim);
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
		ApplyAnimationFrame(1.0);
		UpdateShake(DeltaSeconds);
		UpdateLockMarker(DeltaSeconds);
		return;
	}

	// The one place where the logic advances: whole 60 Hz steps, whatever the frame rate.
	const FFixedStepResult Result = Stepper.Advance(DeltaSeconds);
	for (int32 Step = 0; Step < Result.Steps; ++Step)
	{
		RunLogicStep();
		if (PlayerHitStop.IsActive())
		{
			break;
		}
	}
	if (Result.Steps > 0)
	{
		UpdateCameraDistance(Result.Steps * FixedStepSeconds);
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
	bDodgeQueued = false;
	bAttackQueued = false;
	if (Health.IsDefeated())
	{
		// Down: nothing the player presses counts any more.
		Intent = FPlayerIntent();
	}

	Events.Reset();
	++StepCounter;
	StepLock(Intent);
	Motion.Step(Intent, Rig.Yaw, Tuning.Player, StepCounter, Events);
	if (Motion.GetCombo().IsHitWindowOpen())
	{
		ResolveSwing();
	}
	StepHealth();
	StepAnimation();

	// The engine moves the capsule with this velocity (and slides it along walls and floors); a blow taken pushes on top of it.
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const FVector2D Velocity = Motion.GetVelocity() + Health.GetKnockbackVelocity(HealthTuning.Params);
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

void ACenizaPlayerCharacter::StepAnimation()
{
	const bool bGrounded = !GetCharacterMovement()->IsFalling();
	// The hurt state lasts as long as its clip; the defeat holds the collapse (A_Fall).
	const bool bDefeated = Health.IsDefeated();
	const bool bHurt = !bDefeated && HurtTime < AnimTuning.Anim.ClipLength[static_cast<int32>(EAnimClip::Hurt)];
	FAnimInput AnimInput = MakeAnimInput(Motion, bGrounded, bHurt, HurtTime);
	AnimInput.bDefeated = bDefeated;
	AnimInput.DefeatTime = Health.GetTimeSinceDefeat();
	AnimSelector.Step(AnimInput, AnimTuning.Anim);

	FFaceInput FaceInput;
	FaceInput.bHitWindowOpen = Motion.GetCombo().IsHitWindowOpen();
	FaceInput.bHurt = bHurt;
	const int32 Expression = static_cast<int32>(Face.Step(FaceInput, AnimTuning.Face, FaceRng));
	if (Expression != ShownExpression && FaceMaterial)
	{
		ShownExpression = Expression;
		FaceMaterial->SetScalarParameterValue(ExpressionParameterName, static_cast<float>(Expression));
	}
}

void ACenizaPlayerCharacter::ApplyAnimationFrame(double Alpha)
{
	if (AnimInstance)
	{
		AnimInstance->SetFrame(AnimSelector.GetPose(), Alpha);
	}
}

void ACenizaPlayerCharacter::ApplyAdventureGear(const FProgress& Progress, const FGameCatalog& Catalog)
{
	Motion.GetMutableDodge().SetCooldownFactor(DodgeCooldownFactor(Progress, Catalog));
	BladeDamageFactor = TempleDamageFactor(Progress, Catalog);
	bArmed = Progress.HasFlag(StoryFlags::BladeTaken);
	BladeMesh->SetVisibility(bArmed);
}

void ACenizaPlayerCharacter::PlaceAt(const FVector& Location, double YawDegrees, bool bTurnCamera)
{
	const FRotator Facing(0.0, YawDegrees, 0.0);
	StartTransform = FTransform(Facing, Location, GetActorScale3D());
	SetActorLocationAndRotation(Location, Facing, false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->Velocity = FVector::ZeroVector;
	const double Yaw = FMath::DegreesToRadians(YawDegrees);
	Motion.Reset(Yaw);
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
}
