#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "GameFramework/Character.h"

#include "CenizaAnimSelector.h"
#include "CenizaBalance.h"
#include "CenizaBlockedMotion.h"
#include "CenizaCamera.h"
#include "CenizaCameraShake.h"
#include "CenizaCombatKit.h"
#include "CenizaEnemy.h"
#include "CenizaFace.h"
#include "CenizaFixedStep.h"
#include "CenizaGuardianParams.h"
#include "CenizaHitStop.h"
#include "CenizaLogicEvent.h"
#include "CenizaPlayerHealth.h"
#include "CenizaPlayerMotion.h"
#include "CenizaProjectile.h"
#include "CenizaRng.h"
#include "CenizaSettings.h"
#include "CenizaTargetLock.h"

#include "CenizaPlayerCharacter.generated.h"

class UCameraComponent;
class UCenizaAnimInstance;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class USpringArmComponent;
class UCenizaArenaSubsystem;
class UCenizaBossSubsystem;
class UCenizaCombatSubsystem;
class UCenizaFeedbackSubsystem;
class UCenizaSettingsSubsystem;
class UCenizaTravelSubsystem;
class UCenizaZoneSubsystem;
struct FInputActionValue;

namespace Ceniza
{
	struct FGameCatalog;
	struct FProgress;
} // namespace Ceniza

/**
 * The playable character. It holds no rules: the motion (movement relative to the camera, the dodge, the 3-hit combo) and
 * the camera orbit are Ceniza::FPlayerMotion and Ceniza::FCameraRig, advanced at 60 Hz fixed steps from the one Tick; this
 * class feeds them the player's input and applies the result (velocity to the movement component, facing, camera, animation,
 * blows offered to the targets, the small hit shake of the camera). The abilities and the cracks of a zone are asked in the
 * same step, and the Dash is the one movement made by placing the body along its planned line.
 *
 * The camera only turns when the player turns it; the only other thing that moves it is the short hit shake, which
 * "Reduce motion" removes. The animation is Ceniza::FAnimSelector (which clips, at what time, with what weight) drawn by
 * UCenizaAnimInstance, at the speed the body really moves (Ceniza::FBlockedMotion: against a wall the legs stop and the Blade is
 * lowered); the face expression is Ceniza::FFace driving a parameter of the face material; the Blade of Light is a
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

	/** True while a blow would not count: the window of the dodge, the one after a hit, a defeat and a journey between zones. */
	bool IsInvulnerable() const { return IsTravelLocked() || Health.IsInvulnerable(Motion.IsInvulnerable(Tuning.Player)); }

	/** True while a journey has the control (CenizaPlayerCharacterTravel.cpp): the player's input does not move the body. */
	bool IsTravelLocked() const;

	/** The journey takes the character: nothing held, nothing queued, standing where it is. */
	void BeginTravelLock();

	/** Walks straight along Heading for up to Seconds, only as far as it can without bumping or falling. */
	void ScriptWalk(const FVector2D& Heading, double Seconds);

	/** Health in quarters of heart (HUD, debug panel). */
	const Ceniza::FPlayerHealth& GetHealth() const { return Health; }

	const Ceniza::FHealthParams& GetHealthParams() const { return HealthTuning.Params; }

	bool IsDefeated() const { return Health.IsDefeated(); }

	/** The target lock: who it holds (INDEX_NONE if nobody). */
	int32 GetLockTargetId() const { return Lock.GetTargetId(); }

	/** The enemy the lock holds, or null. */
	class ACenizaEnemy* GetLockedEnemy() const;

	/** Where the lock mark goes over who is held (an enemy or the boss) and its name. False if nobody is held. */
	bool GetLockedSpot(FVector& OutMark, FName& OutNameKey) const;

	/** A blow from outside the arena (the boss). True if it counted. */
	bool TakeBlow(double Quarters, const FVector2D& From, int32 SourceId);

	/** Charges of Light, counter-attack and the fight rule, for the HUD (CenizaPlayerCharacterKit.cpp). */
	const Ceniza::FCombatKit& GetCombatKit() const { return Kit; }

	/** New numbers for the kit (what the player wears). */
	Ceniza::FCombatKit& GetMutableCombatKit() { return Kit; }

	/** The one "there is a fight" of the game. */
	bool IsInCombat() const { return Kit.IsInCombat(); }

	/** An attack is being played (CenizaTalisman.h): no talisman is changed then. */
	bool IsMidAttack() const;

	/** Where the roll started, while an attack dodged now is perfect. */
	bool GetDodgeOrigin(FVector2D& Out) const { return Kit.GetDodgeOrigin(Out); }

	/** An attack that would have reached the player, or where the roll started, did not hurt: rewarded if the roll was in time. */
	void NotifyAttackDodged(uint64 Attack);

	/** A shot of the Pulse reached something. */
	void NotifyPulseHit(const Ceniza::FPulseHit& Hit) { Kit.NotifyPulseHit(Hit); }

	/** Resting at a beacon. */
	void RestKit() { Kit.Rest(); }

	/** A perfect dodge was just rewarded: for what is seen and heard of it. */
	DECLARE_MULTICAST_DELEGATE(FOnPerfectDodge);
	FOnPerfectDodge OnPerfectDodge;

	/** Fires once, when the defeat has been on screen for Health.DeathScreenDelay: the controller shows the death screen. */
	DECLARE_MULTICAST_DELEGATE(FOnDeathScreenDue);
	FOnDeathScreenDue OnDeathScreenDue;

	/** The player tries again: full health, back where it started, nothing held. The arena is restarted by the controller. */
	void Revive();

	/** What the worn talismans add when the Dash breaks an armour. */
	const Ceniza::FGuardianBreakBonus& GetBreakBonus() const { return BreakBonus; }

	/** The adventure: wait between rolls, bite of the Blade, whether it is carried yet and what the talismans change. */
	void ApplyAdventureGear(const Ceniza::FProgress& Progress, const Ceniza::FGameCatalog& Catalog);

	/** Health for the rules of the adventure (beacon, potion, loading a game). */
	Ceniza::FPlayerHealth& GetMutableHealth() { return Health; }

	/** Puts the character on an arrival point, where it also comes back to after falling. bTurnCamera only on entering a level. */
	void PlaceAt(const FVector& Location, double YawDegrees, bool bTurnCamera);

	/** The Blade of Light, for what is drawn around it. */
	UStaticMeshComponent* GetBladeMesh() const { return BladeMesh; }

	/** False in the adventure until the Blade of Light is taken: it is not shown and the attack does nothing. */
	bool IsArmed() const { return bArmed; }

#if !UE_BUILD_SHIPPING
	/** Development: takes all the health at once (the defeat follows as if an enemy had done it). */
	void DebugDefeat();

	/** Development: a fight with this many charges of Light left (they refill once it is over, as in play). */
	void DebugSetCharges(int32 Charges);

	/** Development: an attack dodged perfectly, so the counter-attack waits. */
	void DebugWinCounter();

	/** Development: turns the camera to these angles (degrees). bSettle: places it at once where it would end up standing still. */
	void DebugSetCamera(double YawDegrees, double PitchDegrees, bool bSettle);
#endif

	const Ceniza::FPlayerMotion& GetMotion() const { return Motion; }

	const Ceniza::FCameraRig& GetCameraRig() const { return Rig; }

	const FCenizaPlayerTuning& GetTuning() const { return Tuning; }

	/** True while the Dash carries the body. */
	bool IsDashMoving() const { return bDashMoving; }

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
	void OnAttackReleased();
	void OnPulsePressed();
	void OnDashPressed();
	void OnLockPressed();
	void OnLookStickReleased();

	void OnSettingsChanged(const Ceniza::FSettings& Settings);

	void LoadCharacterAssets();
	void LoadBlade(FName Id);
	void LoadClips();
	void ApplySettings(const Ceniza::FSettings& Settings);
	void RunLogicStep();
	/** The kit's numbers, and one step of it with what is going on around (CenizaPlayerCharacterKit.cpp). */
	void LoadKit();
	void StepKit();
	/** The walk of a journey (CenizaPlayerCharacterTravel.cpp). */
	double MeasureWalk(const FVector2D& Heading, double Wanted) const;
	void StepScriptedWalk(Ceniza::FPlayerIntent& Intent);
	/** The abilities and the cracks of the zone (CenizaPlayerCharacterAbilities.cpp). */
	void StepAbility(bool bPulse, bool bDash);
	/** True if the character stood over a crack and was put back on the safe edge. */
	bool StepCrackGuard();
	void StartDashMove(const FVector2D& From, const FVector2D& To);
	/** Places the body Alpha of a step along the Dash. */
	void ShowDash(double Alpha);
	/** The body is on foot again; bCancel: the Dash is cut where it is. */
	void EndDashMove(bool bCancel);
	/** The camera against the world, and hiding the body when it ends up inside it (CenizaPlayerCharacterCamera.cpp). */
	void UpdateCamera(double Dt);
	void UpdateCameraBodyHide(double Dt);
	void ApplyLook(double RightRadians, double UpRadians);
	void ApplyCameraRig();
	void ApplyFacing(double Alpha);
	/** One logic step of the animation selector and of the face (after the motion's step). */
	void StepAnimation();
	/** Hands the selector's pose to the animation instance, with the render offset of Alpha. */
	void ApplyAnimationFrame(double Alpha);
	/** Turns the Blade toward the ground by as much as BodyBlock says (0: as the clip holds it). */
	void ApplyBladeLowering();

	/** Offers the open swing to the targets of the world and reacts to the blows that landed (CenizaPlayerCharacterCombat.cpp). */
	void ResolveSwing();
	void StartShake();
	void UpdateShake(float DeltaSeconds);

	/** Health, defeat and the freeze of a landed blow (CenizaPlayerCharacterHealth.cpp). */
	void BindToArena();
	void UnbindFromArena();
	bool OnEnemyStrike(int32 EnemyId, const Ceniza::FEnemyStrike& Strike);
	void OnProjectileContact(const Ceniza::FProjectileContact& Contact);
	void BeginDefeat();
	void StepHealth();
	void RequestHitStop();

	/** Target lock (CenizaPlayerCharacterLock.cpp). */
	void StepLock(Ceniza::FPlayerIntent& Intent);
	void TrySwitchLock(double StickX);
	/** Who the lock can pick: the enemies and the boss. */
	void GatherLockCandidates();
	void UpdateLockMarker(float DeltaSeconds);
	void LoadLockMarker();
	void ReleaseLock();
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

	UPROPERTY(Transient)
	TObjectPtr<UCenizaArenaSubsystem> ArenaSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaTravelSubsystem> TravelSubsystem;

	/** Null outside a world; does nothing outside a zone. */
	UPROPERTY(Transient)
	TObjectPtr<UCenizaZoneSubsystem> ZoneSubsystem;

	/** Null outside a world; has no boss outside its room's zone. */
	UPROPERTY(Transient)
	TObjectPtr<UCenizaBossSubsystem> BossSubsystem;

	/** The mark over the enemy the lock holds. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> LockMarker;

	Ceniza::FPlayerMotion Motion;
	Ceniza::FCameraRig Rig;
	Ceniza::FCameraBodyHide BodyHide;
	/** Height scale of the character (the twins differ): the camera's idea of the body grows with it. */
	float BodyScale = 1.0f;
	Ceniza::FFixedStepper Stepper;
	Ceniza::FLookSettings LookSettings;
	Ceniza::FCameraShake Shake;
	FCenizaPlayerTuning Tuning;
	FCenizaAnimTuning AnimTuning;
	Ceniza::FPlayerHealth Health;
	FCenizaHealthTuning HealthTuning;
	Ceniza::FHitStop PlayerHitStop;
	Ceniza::FCombatKit Kit;
	Ceniza::FGuardianBreakBonus BreakBonus;
	Ceniza::FTargetLock Lock;
	Ceniza::FLockParams LockParams;
	FCenizaLockMarkerTuning LockMarkerTuning;
	TArray<Ceniza::FLockCandidate> LockCandidates;
	/** Events of health and lock, handled at once (they do not come from the player's own step). */
	TArray<Ceniza::FLogicEvent> SideEvents;
	FTransform StartTransform;
	/** Seconds since the last damage taken (large when none): drives the hurt animation and the effort face. */
	double HurtTime = 1.0e6;
	double LockMarkerClock = 0.0;
	/** Seconds since the last Pulse (large when none): drives its gesture. */
	double PulseAge = 1.0e6;
	double BladeDamageFactor = 1.0;
	/** The straight line of the Dash in progress, and the body's heights at its ends. */
	FVector DashFrom = FVector::ZeroVector;
	FVector DashTo = FVector::ZeroVector;
	bool bDashMoving = false;
	bool bPulseQueued = false;
	bool bDashQueued = false;
	bool bArmed = true;
	bool bDeathScreenSent = false;
	bool bStickSwitchArmed = true;
	Ceniza::FAnimSelector AnimSelector;
	/** How much the walls and the rocks hold the body back, for the legs and the Blade. */
	Ceniza::FBlockedMotion BodyBlock;
	Ceniza::FFace Face;
	/** Seeded generator of the face's blinks: the same blinks in every run. */
	Ceniza::FRng FaceRng;

	/** Events of the last logic step; reused every step. */
	TArray<Ceniza::FLogicEvent> Events;
	FCollisionQueryParams CameraTraceParams;
	FDelegateHandle SettingsHandle;

	FVector2D MoveInput = FVector2D::ZeroVector;
	/** The walk a journey asks for: where to, how far is left and for how long. */
	FVector2D ScriptHeading = FVector2D::ZeroVector;
	double ScriptDistance = 0.0;
	double ScriptSeconds = 0.0;
	/** The velocity on the ground last asked of the movement component: compared with what the body did. */
	FVector2D AskedVelocity = FVector2D::ZeroVector;
	/** From the grip to the tip of the Blade, in its own axes. */
	FVector BladeAxis = FVector::ZeroVector;
	int64 StepCounter = 0;
	int32 ShownExpression = -1;
	FName CharacterId;
	float LastAppliedYaw = 0.0f;
	Ceniza::ELocomotion CurrentLocomotion = Ceniza::ELocomotion::Idle;
	bool bWalkHeld = false;
	bool bDodgeQueued = false;
	bool bAttackQueued = false;
	bool bAttackHeld = false;
	bool bReady = false;
	bool bBladeTurned = false;
};
