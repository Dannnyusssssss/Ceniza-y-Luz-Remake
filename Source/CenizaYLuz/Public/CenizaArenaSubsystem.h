#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"

#include "CenizaEnemy.h"
#include "CenizaEnemyData.h"
#include "CenizaFixedStep.h"
#include "CenizaGroundTrace.h"
#include "CenizaLogicEvent.h"
#include "CenizaProjectile.h"
#include "CenizaPulse.h"
#include "CenizaRng.h"
#include "CenizaShockwave.h"
#include "CenizaTargetLock.h"
#include "CenizaWaves.h"

#include "CenizaArenaSubsystem.generated.h"

class ACenizaEnemy;
class ACenizaEnemyProjectile;
class UCenizaCombatSubsystem;
class UStaticMesh;

/** Where one enemy of a zone lives. */
struct FCenizaRoamSpawn
{
	FName Kind;
	/** On the ground. */
	FVector Location = FVector::ZeroVector;
	double YawRadians = 0.0;
};

/**
 * The director of the practice arena: runs the waves (Ceniza::FWaveRunner), creates the enemies from the data at the spawn points of the
 * map (the TargetPoint actors tagged EnemySpawn and Spawn<index>), advances all of them and the projectiles in 60 Hz fixed steps with
 * a seeded generator, and moves the visuals each frame. It owns the pools of enemy and projectile actors (nothing is created while
 * fighting once the pool is warm) and it only ticks while an arena runs.
 *
 * What it tells the rest of the game (the player's health arrives in the next step of the project):
 *  - an enemy's attack touches the player: StrikeHandler (return true if the blow counted, so the enemy does not hurt again with it);
 *  - a projectile reached the player: OnProjectileContact;
 *  - lock-on candidates and enemies by id: GatherLockCandidates and FindEnemy.
 *
 * The zones of the adventure use the same director without waves (StartRoaming): the enemies stand where the map puts them,
 * lose interest when the player walks away and come back only when the zone says so.
 */
UCLASS()
class CENIZAYLUZ_API UCenizaArenaSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The attack of an enemy touches the player. True if it counted (the enemy marks it as landed). Without a handler it always counts. */
	DECLARE_DELEGATE_RetVal_TwoParams(bool, FStrikeHandler, int32 /*EnemyId*/, const Ceniza::FEnemyStrike& /*Strike*/);

	/** A projectile reached the player (it is already gone). */
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnProjectileContact, const Ceniza::FProjectileContact&);

	/** An attack (CenizaAttackKey.h) would have reached where the player's roll started, or passed through the roll. */
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnAttackDodged, uint64 /*Attack*/);

	/** The logic reported an event of the arena (waves, attacks, defeats). Events are only valid during the call. */
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnArenaEvent, const Ceniza::FLogicEvent&);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bRunning; }

	/**
	 * Starts the waves with Player as the target. False (and an error in the log) if the data, the assets or the spawn points of the map
	 * are missing. Anything running is stopped first.
	 */
	bool StartArena(APawn* Player);

	/** A zone: one enemy at each spawn, no waves. False if the data cannot be read. Anything running is stopped first. */
	bool StartRoaming(APawn* Player, TConstArrayView<FCenizaRoamSpawn> Spawns);

	/**
	 * The enemies of the zone go back to their places, whole (resting at a beacon, coming back after falling): they rise out of
	 * the mist there, not alerted. bRise false: already there (coming into the zone).
	 */
	void ResetRoaming(bool bRise = true);

	/*
	 * The enemies a boss calls to its side, in a zone (CenizaArenaSummons.cpp; the rule is Ceniza::FGuardianEncounter).
	 */

	/** Makes Count free bodies of the kind ahead of time, so none is created in the middle of the fight. */
	void PrewarmSummons(FName Kind, int32 Count);

	/** True if one of this kind can stand at Spot, with a way to it from From (on the floor around FeetZ). */
	bool IsSummonSpotClear(FName Kind, const FVector2D& Spot, const FVector2D& From, double FeetZ);

	/** One rises at GroundLocation, already after the player. False if it cannot (no zone, no such kind). */
	bool Summon(FName Kind, const FVector& GroundLocation, double YawRadians, double HealthFactor);

	/** Every called enemy fades into ash, unrewarded. */
	void VanishSummons();

	/** How many of them are alive (appearing or fighting). */
	int32 GetSummonCount() const;

	/** True while the waves of the arena run (not in a zone). */
	bool IsWaveMode() const { return bRunning && !bRoaming; }

	/** Removes every enemy and projectile and stops. */
	void StopArena();

	bool IsRunning() const { return bRunning; }

	/**
	 * The player was defeated and tries again: the enemies in play and the projectiles go away and the current wave starts over after
	 * the first wait (waves already cleared stay cleared; the lap and its tougher enemies stay). False if the arena is not running.
	 */
	bool RetryWave();

	/** The player is down (or back): the enemies stop attacking. */
	void SetPlayerAlive(bool bAlive) { bPlayerAlive = bAlive; }

	/** Fills Out (cleared first) with the enemies the lock can pick: position, and whether they can be targeted. */
	void GatherLockCandidates(TArray<Ceniza::FLockCandidate>& Out) const;

	/** Appends the enemies a Pulse can hurt now and the projectiles it can cut. */
	void GatherPulseTargets(TArray<Ceniza::FPulseTarget>& Out) const;

	/** Takes a projectile out of the air. False if there is none with this id. */
	bool CutProjectile(int32 ProjectileId);

	/** The active enemy with this logic id, or null. */
	ACenizaEnemy* FindEnemy(int32 EnemyId) const;

	/** How many enemies are in play (appearing, fighting or fading). */
	int32 GetActiveEnemyCount() const;

	/** Calls Visitor for each enemy in play. */
	void ForEachActiveEnemy(TFunctionRef<void(ACenizaEnemy&)> Visitor) const;

	const Ceniza::FWaveRunner& GetRunner() const { return Runner; }

	const Ceniza::FProjectileField& GetProjectiles() const { return Projectiles; }

	/** The stone waves running now (and those that just ended), for the effects. */
	const Ceniza::FShockwaveField& GetShockwaves() const { return Shockwaves; }

	/** Height of the ground under the front of a wave; false if there is no such wave. */
	bool GetShockwaveGround(int32 WaveId, double& OutZ) const;

	const FCenizaArenaData& GetData() const { return Data; }

	/** How many spawn points the map offers. */
	int32 GetSpawnPointCount() const { return SpawnPoints2D.Num(); }

	/** Number of logic steps run so far. */
	int64 GetStepIndex() const { return StepIndex; }

#if !UE_BUILD_SHIPPING
	/** Development: defeats every enemy in play as a blow would (events and sparks included). Returns how many. */
	int32 DebugDefeatAll();
#endif

	FStrikeHandler StrikeHandler;
	FOnProjectileContact OnProjectileContact;
	FOnAttackDodged OnAttackDodged;
	FOnArenaEvent OnArenaEvent;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	bool CollectSpawnPoints();
	/** Data, seed, events and the player: what arena and zone share. False without enemy data. */
	bool Prepare(APawn& InPlayer);
	void Prewarm();
	/** A free enemy of the kind from the pool, or a new one. */
	ACenizaEnemy* AcquireEnemy(FName Kind);
	ACenizaEnemy* CreateEnemy(FName Kind);
	void SpawnEnemy(const Ceniza::FSpawnOrder& Order, const FVector2D& PlayerPos);
	void RunStep();
	void HandleEvents();
	void HandleDefeated(int32 EnemyId);

	/** Projectiles (CenizaArenaProjectiles.cpp). */
	void FireProjectile(const ACenizaEnemy& Source, const Ceniza::FProjectileSpawn& Shot);
	void StepProjectiles(const Ceniza::FProjectileTarget& Target);
	ACenizaEnemyProjectile* AcquireProjectileActor();
	void ReleaseAllProjectiles();

	/** Stone waves (CenizaArenaShockwaves.cpp). */
	void StartShockwave(const ACenizaEnemy& Source, const Ceniza::FShockwaveSpawn& Spawn);
	void StepShockwaves(const Ceniza::FProjectileTarget& Target);
	/** The waves and everything in flight gone (a retry, a reset, leaving). */
	void ClearShockwaves();
	/** The attack turns and what each enemy is told about the player. */
	void ShareTurns(Ceniza::FEnemyContext& Context);

	UPROPERTY(Transient)
	TArray<TObjectPtr<ACenizaEnemy>> EnemyPool;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ACenizaEnemyProjectile>> ProjectilePool;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> ProjectileShape;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaCombatSubsystem> Combat;

	TWeakObjectPtr<APawn> Player;

	FCenizaArenaData Data;
	Ceniza::FWaveRunner Runner;
	Ceniza::FProjectileField Projectiles;
	Ceniza::FShockwaveField Shockwaves;
	/** The height the front of a wave follows the ground at. */
	struct FWaveHeight
	{
		int32 Id = 0;
		double Ground = 0.0;
	};
	TArray<FWaveHeight, TInlineAllocator<Ceniza::MaxLiveShockwaves>> WaveHeights;
	FCenizaGroundTrace WaveTrace;
	/** The enemies in play, for the turns (reused: no allocation once grown). */
	TArray<Ceniza::FEnemy*> TurnList;
	/** How far from the player a shot of theirs can land. */
	double PlayerReach = 0.0;
	/** The ground under the projectiles. */
	FCenizaGroundTrace ProjectileGround;
	Ceniza::FFixedStepper Stepper;
	Ceniza::FRng Rng;

	/** Where the enemies appear: the points of the map, in order of their Spawn<index> tag. */
	TArray<FVector> SpawnPoints3D;
	TArray<FVector2D> SpawnPoints2D;

	/** The enemies of the zone (roaming only). */
	TArray<FCenizaRoamSpawn> RoamSpawns;

	/** Reused every step: no allocation once they have grown. */
	TArray<Ceniza::FLogicEvent> Events;
	TArray<Ceniza::FSpawnOrder> Orders;
	TArray<Ceniza::FProjectileContact> Contacts;

	double AnimFade = 0.0;
	int64 StepIndex = 0;
	int32 NextEnemyId = 0;
	bool bRunning = false;
	bool bPlayerAlive = true;
	bool bRoaming = false;
};
