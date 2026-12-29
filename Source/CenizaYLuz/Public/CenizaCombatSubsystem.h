#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"

#include "CenizaCombo.h"
#include "CenizaEnemy.h"
#include "CenizaGroundTrace.h"
#include "CenizaLogicEvent.h"

#include "CenizaCombatSubsystem.generated.h"

class ACenizaDummy;
class ACenizaEnemy;

/**
 * Knows the targets of the world: each one registers when it starts and leaves when it ends, so a blow never searches
 * for actors. Resolving a swing offers it to every target (there are only a few); each one decides with the pure rules.
 * The practice dummy and the enemies of the arena are targets; the blows on enemies go through Ceniza::ApplyStrike.
 * A blow does not go through the static world: walls, pillars, trunks and closed gates cover a target (Ceniza::IsStrikeLineClear).
 * The rule is the same both ways: the blade on an enemy and an enemy on the player (IsBlowCovered).
 */
UCLASS()
class CENIZAYLUZ_API UCenizaCombatSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** An enemy was defeated by a blow (EnemyId is the logic id of the enemy). */
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnEnemyDefeated, int32 /*EnemyId*/);

	/** A defeated enemy dropped sparks (the zone scatters them on the ground; elsewhere they are only logged). */
	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnSparksDropped, int32 /*EnemyId*/, int32 /*Count*/);

	/** The front of an enemy took only part of a Pulse (for the spark that says so). */
	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnPulseResisted, int32 /*EnemyId*/, const FVector& /*EnemyLocation*/);

	void RegisterDummy(ACenizaDummy* Dummy);
	void UnregisterDummy(ACenizaDummy* Dummy);

	void RegisterEnemy(ACenizaEnemy* Enemy);
	void UnregisterEnemy(ACenizaEnemy* Enemy);

	/**
	 * Height above the attacker's feet (cm) at which the way to a target is looked at, about where the blade passes: what is lower
	 * (a small rock, a curb, a planter, a chest) does not cover anything.
	 */
	static constexpr float BladeLineHeight = 120.0f;
	/** Thickness (cm, radius) of that line. */
	static constexpr float BladeLineRadius = 5.0f;

	/**
	 * Offers the swing to every target. Returns how many were hit; their events are appended to Events.
	 * AttackerFeet is in the world (cm) and FacingYaw in radians. bCounter: the swing staggers any enemy it hurts.
	 * OutFoesHurt: how many of the hit were enemies or the boss (the practice dummy is not one).
	 */
	int32 ResolveSwing(const FVector& AttackerFeet, double FacingYaw, const Ceniza::FComboStepParams& Swing, int32 SwingId, int64 Step,
		TArray<Ceniza::FLogicEvent>& Events, bool bCounter = false, int32* OutFoesHurt = nullptr);

	/**
	 * A shot of the Pulse reached the enemy EnemyId (the rules of the shot already saw that nothing was in the way). The blow
	 * counts like one of the Blade: events, freeze, defeat and sparks. ShotId is the shot's (negative).
	 */
	bool ResolveShot(int32 EnemyId, int32 ShotId, double Damage, const FVector2D& From, int64 Step, TArray<Ceniza::FLogicEvent>& Events);

	/**
	 * True if the static world covers a target of this radius from a melee blow struck by someone whose feet are at AttackerFeet
	 * (cm): its centre and both of its sides are behind something at least as high as the line of the blade.
	 */
	bool IsBlowCovered(const FVector& AttackerFeet, const FVector2D& TargetPos, double TargetRadius);

	/** The first registered dummy (the debug overlay shows its health), or null. */
	ACenizaDummy* GetFirstDummy() const;

	int32 GetDummyCount() const { return Dummies.Num(); }

	int32 GetEnemyCount() const { return Enemies.Num(); }

	FOnEnemyDefeated OnEnemyDefeated;
	FOnSparksDropped OnSparksDropped;
	FOnPulseResisted OnPulseResisted;

private:
	/** Something of the static world stands between the attacker and this point, at the height of the blade. */
	bool IsLineBlocked(const FVector& AttackerFeet, const FVector2D& To);
	/** What follows the blows on enemies reported since FirstEvent: their freeze, the defeats and the sparks. */
	void ReactToBlows(const TArray<Ceniza::FLogicEvent>& Events, int32 FirstEvent, int64 Step);

	TArray<TWeakObjectPtr<ACenizaDummy>> Dummies;
	TArray<TWeakObjectPtr<ACenizaEnemy>> Enemies;
	/** The logic of the enemies in play, rebuilt for each blow (the capacity stays: no allocation after the first). */
	TArray<Ceniza::FEnemy*> Targets;
	/** Looks for what covers a target; only targets the blow would reach are asked about. */
	FCenizaGroundTrace BladeTrace;
};
