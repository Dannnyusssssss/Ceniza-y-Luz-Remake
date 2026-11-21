#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "GameFramework/Character.h"

#include "CenizaAnimSelector.h"
#include "CenizaBalance.h"
#include "CenizaCamera.h"
#include "CenizaCameraShake.h"
#include "CenizaFace.h"
#include "CenizaFixedStep.h"
#include "CenizaLogicEvent.h"
#include "CenizaPlayerMotion.h"
#include "CenizaRng.h"
#include "CenizaSettings.h"

#include "CenizaPlayerCharacter.generated.h"

class UCameraComponent;
struct FCenizaCharacterAssetPaths;
class UCenizaAnimInstance;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class USpringArmComponent;
class UCenizaCombatSubsystem;
class UCenizaFeedbackSubsystem;
class UCenizaSettingsSubsystem;
struct FInputActionValue;

/**
 * The playable character. It holds no rules: the motion (movement relative to the camera, the dodge, the 3-hit combo) and
 * the camera orbit are Ceniza::FPlayerMotion and Ceniza::FCameraRig, advanced at 60 Hz fixed steps from the one Tick; this
 * class feeds them the player's input and applies the result (velocity to the movement component, facing, camera, animation,
 * blows offered to the targets, the small hit shake of the camera).
 *
 * The camera only turns when the player turns it; the only other thing that moves it is the short hit shake, which
 * "Reduce motion" removes. The animation is Ceniza::FAnimSelector (which clips, at what time, with what weight) drawn by
 * UCenizaAnimInstance; the face expression is Ceniza::FFace driving a parameter of the face material; the Blade of Light is a
 * static mesh on the socket weapon_r of the right hand.
 */
UCLASS()
class CENIZAYLUZ_API ACenizaPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ACenizaPlayerCharacter();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** True during the invulnerability window of the dodge (the combat reads this). */
	bool IsInvulnerable() const { return Motion.IsInvulnerable(Tuning.Player); }

	const Ceniza::FPlayerMotion& GetMotion() const { return Motion; }

	const Ceniza::FCameraRig& GetCameraRig() const { return Rig; }

	const FCenizaPlayerTuning& GetTuning() const { return Tuning; }

	/** What the character is doing now (for the animation and the debug overlay). */
	Ceniza::ELocomotion GetCurrentLocomotion() const { return CurrentLocomotion; }

	/** Row name of the character in DT_Characters. */
	FName GetCharacterId() const { return CharacterId; }

	/** Forgets pressed movement and walk keys (when the game pauses, so nothing stays "held" through it). */
	void ClearHeldInput();

private:
	// Input events (Enhanced Input). Held state is kept until the matching release event.
	void OnMove(const FInputActionValue& Value);
	void OnMoveReleased();
	void OnLookMouse(const FInputActionValue& Value);
	void OnLookStick(const FInputActionValue& Value);
	void OnWalkPressed();
	void OnWalkReleased();
	void OnDodgePressed();
	void OnAttackPressed();

	void OnSettingsChanged(const Ceniza::FSettings& Settings);

	void LoadCharacterAssets();
	void LoadBlade(const FCenizaCharacterAssetPaths& Paths, FName Id);
	void LoadClips();
	void ApplySettings(const Ceniza::FSettings& Settings);
	void RunLogicStep();
	void UpdateCameraDistance(double Dt);
	void ApplyLook(double RightRadians, double UpRadians);
	void ApplyCameraRig();
	void ApplyFacing(double Alpha);
	/** One logic step of the animation selector and of the face (after the motion's step). */
	void StepAnimation();
	/** Hands the selector's pose to the animation instance, with the render offset of Alpha. */
	void ApplyAnimationFrame(double Alpha);

	/** Offers the open swing to the targets of the world and reacts to the blows that landed (CenizaPlayerCharacterCombat.cpp). */
	void ResolveSwing();
	void StartShake();
	void UpdateShake(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USpringArmComponent> CameraArm;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	/** The Blade of Light, on the socket of the right hand. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> BladeMesh;

	/** The face's own material (the slot Face of the mesh): the code sets its parameter Expression. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FaceMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaAnimInstance> AnimInstance;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaSettingsSubsystem> SettingsSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaFeedbackSubsystem> FeedbackSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaCombatSubsystem> CombatSubsystem;

	Ceniza::FPlayerMotion Motion;
	Ceniza::FCameraRig Rig;
	Ceniza::FFixedStepper Stepper;
	Ceniza::FLookSettings LookSettings;
	Ceniza::FCameraShake Shake;
	FCenizaPlayerTuning Tuning;
	FCenizaAnimTuning AnimTuning;
	Ceniza::FAnimSelector AnimSelector;
	Ceniza::FFace Face;
	/** Seeded generator of the face's blinks: the same blinks in every run. */
	Ceniza::FRng FaceRng;

	/** Events of the last logic step; reused every step. */
	TArray<Ceniza::FLogicEvent> Events;
	FCollisionQueryParams CameraTraceParams;
	FDelegateHandle SettingsHandle;

	FVector2D MoveInput = FVector2D::ZeroVector;
	int64 StepCounter = 0;
	int32 ShownExpression = -1;
	FName CharacterId;
	float LastAppliedYaw = 0.0f;
	Ceniza::ELocomotion CurrentLocomotion = Ceniza::ELocomotion::Idle;
	bool bWalkHeld = false;
	bool bDodgeQueued = false;
	bool bAttackQueued = false;
	bool bReady = false;
};
