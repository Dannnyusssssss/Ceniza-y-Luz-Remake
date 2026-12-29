#pragma once

#include "CoreMinimal.h"
#include "AI/Navigation/NavigationTypes.h"
#include "GameFramework/Character.h"

#include "CenizaEnemy.h"
#include "CenizaEnemyAnim.h"
#include "CenizaEnemyData.h"
#include "CenizaGroundTrace.h"
#include "CenizaHitStop.h"
#include "CenizaLogicEvent.h"
#include "CenizaRng.h"

#include "CenizaEnemyActor.generated.h"

class UCenizaEnemyAnimInstance;
class UCenizaFeedbackSubsystem;
class UMaterialInstanceDynamic;

/**
 * One enemy of the arena. It holds no rules: Ceniza::FEnemy decides what the enemy wants (where to go, when to warn, attack, fire)
 * and the arena director advances it in 60 Hz fixed steps (StepLogic); this class is the body. The engine moves it (the character
 * movement, with the NavMesh when a wall is in the way), the animation is Ceniza::FEnemyAnimator drawn by UCenizaEnemyAnimInstance
 * (no Animation Blueprint), and the materials get the parameters WindupGlow (the warning of an attack), Dissolve (it rises out of the
 * mist and fades into ash) and HitFlash (a soft tint on a blow, always through the flash limiter).
 *
 * It does not tick by itself: the director calls StepLogic and UpdateFrame. Actors are reused: Configure builds the body of a kind
 * once, Activate puts it in the world and Deactivate gives it back to the pool.
 */
UCLASS()
class CENIZAYLUZ_API ACenizaEnemy : public ACharacter, public Ceniza::IHopGround
{
	GENERATED_BODY()

public:
	ACenizaEnemy();

	/**
	 * Builds the body of one kind: mesh, clips, materials, capsule. False (with an error in the log) if an asset is missing; the actor
	 * then cannot be activated. AnimFade is the clip crossfade in seconds.
	 */
	bool Configure(const FCenizaEnemyDef& InDef, const Ceniza::FEnemyRules& InRules, double AnimFade);

	/**
	 * Puts the enemy in the world with the feet at GroundLocation, looking at YawRadians. Roaming: waits Idle for the player; with
	 * bRises it comes out of the mist first (as the ones that are not roaming always do).
	 */
	void Activate(int32 InId, const FVector& GroundLocation, double YawRadians, double HealthFactor, bool bRoaming, bool bRises = false);

	/** Fades into ash without being defeated: no longer in the way of anyone (Ceniza::FEnemy::Vanish). */
	void Vanish();

	/**
	 * True if a body of this kind can stand at Spot: floor it can walk on (around FeetZ) right there, with a whole way to it from
	 * From. It asks the navigation data: not something to call every step.
	 */
	bool CanStandAt(const FVector2D& Spot, const FVector2D& From, double FeetZ) const;

	/** Takes it out of the world (hidden, no collision, no tick) so it can be used again. */
	void Deactivate();

	bool IsConfigured() const { return bConfigured; }

	bool IsActive() const { return bActive; }

	/**
	 * One logic step (the director calls it every 1/60 s). Out says if the attack touches the player or a projectile is fired. A
	 * melee attack does not touch a player covered by a wall or a closed gate, the same rule as the player's blade.
	 */
	void StepLogic(const Ceniza::FEnemyContext& Context, Ceniza::FRng& Rng, int64 StepIndex, TArray<Ceniza::FLogicEvent>& Events,
		Ceniza::FEnemyOutput& Out);

	/** The leap of the Shooter: true if the floor it walks on goes straight from From to To and no wall is in the way. */
	virtual bool IsHopClear(int32 EnemyId, const FVector2D& From, const FVector2D& To) const override;

	/** Per frame: facing, animation and material parameters, interpolated Alpha of a step past the last logic step. */
	void UpdateFrame(float DeltaSeconds, double Alpha);

	/**
	 * A blow of the player landed on this enemy: it freezes for a moment (its own logic, animation and walk; nothing else in the world
	 * does). Does nothing with "Reduce motion" or if the numbers say no freeze.
	 */
	void RequestHitStop(const Ceniza::FHitStopParams& Params, bool bReduceMotion, int64 StepIndex);

	bool IsHitStopped() const { return HitStop.IsActive(); }

	Ceniza::FEnemy& GetLogic() { return Logic; }

	const Ceniza::FEnemy& GetLogic() const { return Logic; }

	const FCenizaEnemyDef& GetDef() const { return Def; }

	FName GetKind() const { return Def.Params.Name; }

	/** Where the projectile of a Shooter comes out (the bone muzzle); the middle of the body for the others. */
	FVector GetMuzzleLocation() const;

	/** Current values of the material parameters (for tests and the debug panel). */
	float GetDissolveValue() const { return DissolveValue; }

	float GetWindupGlowValue() const { return WindupGlowValue; }

	float GetHitFlashValue() const { return HitFlashValue; }

	/** The agent of the NavMesh this enemy walks on (the smallest configured one that fits its body). */
	const FNavAgentProperties& GetNavAgent() const { return NavAgent; }

	/** The enemy is currently following a path around an obstacle (for tests and the debug panel). */
	bool IsFollowingPath() const { return PathNext < PathPoints.Num(); }

private:
	/** The static world stands between this enemy and the player (UCenizaCombatSubsystem::IsBlowCovered). */
	bool IsPlayerCovered(const Ceniza::FEnemyContext& Context) const;
	void LoadMaterials();
	void SetMaterialScalar(FName Name, float Value);
	void ApplyMaterialValues(float Dissolve, float WindupGlow, float HitFlash);
	float ComputeDissolve() const;
	void StartFlash();
	void UpdateFlash(float DeltaSeconds);
	void SetBodyCollision(bool bOn);

	/** Movement (CenizaEnemyNav.cpp). */
	void ApplyVelocity(const FVector2D& PlayerPos, const FBox2D& ClosedRoom);
	FVector2D SteerAroundWalls(const FVector2D& Wanted, const FVector2D& PlayerPos);
	bool IsWallBetween(const FVector2D& PlayerPos);
	void RequestPath(const FVector2D& PlayerPos);
	void ClearPath();

	UPROPERTY(Transient)
	TObjectPtr<UCenizaEnemyAnimInstance> AnimInstance;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaFeedbackSubsystem> FeedbackSubsystem;

	/** One dynamic material per slot of the mesh (Body, Glow) and one for the overlay (the outline). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	FCenizaEnemyDef Def;
	Ceniza::FEnemyRules Rules;
	Ceniza::FEnemy Logic;
	Ceniza::FEnemyAnimator Animator;
	Ceniza::FHitStop HitStop;
	Ceniza::FEnemyAnimParams AnimParams;
	FNavAgentProperties NavAgent;

	/** Waypoints around an obstacle, and the next one to reach. Reused: the capacity is kept. */
	TArray<FVector, TInlineAllocator<16>> PathPoints;
	int32 PathNext = 0;
	/** Mutable: asking what is in the way changes nothing seen from outside. */
	mutable FCenizaGroundTrace GroundTrace;
	double PathTimer = 0.0;
	double CapsuleHalfHeight = 0.0;

	double FlashDuration = 0.0;
	double FlashLeft = 0.0;
	double LastHealth = 0.0;
	float DissolveValue = -1.0f;
	float WindupGlowValue = -1.0f;
	float HitFlashValue = -1.0f;
	bool bConfigured = false;
	bool bActive = false;
	bool bBodyCollides = false;
	bool bFlashing = false;
};
