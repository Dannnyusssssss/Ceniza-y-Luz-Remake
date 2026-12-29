#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"

#include "CenizaAbility.h"
#include "CenizaCombo.h"
#include "CenizaFixedStep.h"
#include "CenizaGeometry.h"
#include "CenizaGroundTrace.h"
#include "CenizaGuardian.h"
#include "CenizaGuardianEncounter.h"
#include "CenizaGuardianView.h"
#include "CenizaLogicEvent.h"
#include "CenizaPlayerStrike.h"
#include "CenizaProjectile.h"
#include "CenizaPulse.h"
#include "CenizaTargetLock.h"

#include "CenizaBossSubsystem.generated.h"

class ACenizaBossSeal;
class ACenizaEnemyProjectile;
class ACenizaGuardian;
class ACenizaPlayerCharacter;
class UCenizaFeedbackSubsystem;
class UStaticMesh;

namespace Ceniza
{
	struct FBossRoomDef;
	struct FGameCatalog;
} // namespace Ceniza

/** What the screen shows of a boss fight. */
struct FCenizaBossHud
{
	/** Awake and not yet gone. */
	bool bShown = false;
	FName NameKey;
	/** Text of the warning of the attack under way; none between attacks. */
	FName WarningKey;
	int32 Health = 0;
	int32 MaxHealth = 0;
	double Fraction = 0.0;
	/** Share of the health under which the second stage starts (the tick of the bar). */
	double SecondStageAt = 0.0;
	int32 Stage = 1;
	bool bArmored = false;
	bool bStaggered = false;
};

/**
 * The boss of a zone at play: it advances Ceniza::FGuardian in 60 Hz fixed steps, hands the Blade, the Pulse, the Dash and the
 * lock to it, throws its shards and tells ACenizaGuardian what to draw. Beside the fight, Ceniza::FGuardianEncounter shuts the way
 * behind the player (ACenizaBossSeal) and calls enemies. It holds no rules of its own. What the fight means for
 * the adventure (messages, progress, gates, sparks) is told to whoever started it through the delegates. It only ticks while
 * there is a boss, and not while the game is paused. The camera is never touched.
 */
UCLASS()
class CENIZAYLUZ_API UCenizaBossSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	DECLARE_DELEGATE_OneParam(FOnMessage, FName /*TextKey*/);
	DECLARE_DELEGATE(FOnFightOver);
	DECLARE_DELEGATE_TwoParams(FOnSparks, const FVector2D& /*At*/, int32 /*Count*/);
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnSealChanged, bool /*bClosed*/);

	/** Id of the boss in events and targets: no enemy of a zone reaches it. */
	static constexpr int32 BossId = 5000;
	/** The ids of its shards as targets of the Pulse start here, apart from those of the arrows. */
	static constexpr int32 ShardTargetBase = 1 << 24;

	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return Guardian != nullptr; }

	/** Puts the boss of Zone in its room. False (nothing is created) if the zone has none or it was already beaten. */
	bool Start(ACenizaPlayerCharacter& InHero, const Ceniza::FGameCatalog& Catalog, bool bDefeated, FName Zone);

	/** Removes every trace of the fight. */
	void Stop();

	/** The player fell and tries again: asleep and whole, with no spikes, warnings or shards left. */
	void ResetFight();

	bool HasBoss() const { return Guardian != nullptr; }

	/** The blows of the player (CenizaBossCombat.cpp). Their events are appended to Events. */
	int32 ResolveSwing(const FVector& Feet, double Yaw, const Ceniza::FComboStepParams& Swing, int32 SwingId, int64 Step,
		TArray<Ceniza::FLogicEvent>& Events, Ceniza::FIsStrikeBlocked IsBlocked);
	bool ResolveShot(int32 ShotId, double Damage, int64 Step, TArray<Ceniza::FLogicEvent>& Events);
	void NotifyDash(const FVector2D& From, const FVector2D& To, int64 Step, TArray<Ceniza::FLogicEvent>& Events);

	/** Appends the boss and its shards. */
	void GatherPulseTargets(TArray<Ceniza::FPulseTarget>& Out) const;
	/** Takes a shard out of the air by its target id. */
	bool CutShard(int32 TargetId);

	/** Appends the boss while the lock can hold it. */
	void GatherLockCandidates(TArray<Ceniza::FLockCandidate>& Out) const;
	/** Where the lock mark goes and the name to show, if TargetId is the boss and it can be held. */
	bool GetLockSpot(int32 TargetId, FVector& OutMark, FName& OutNameKey) const;

	/** Its body as something solid for the Dash. False if there is none. */
	bool GetBody(Ceniza::FSolidCircle& Out) const;

	/** Its room while it stands: no other enemy may go in. Not valid if there is no boss or it is gone. */
	FBox2D GetClosedRoom() const;

	/** The barrier behind the player: closed only while the fight is on. Never saved. */
	bool IsSealClosed() const;
	/** What it covers on the ground while closed; not valid while open. */
	FBox2D GetSealArea() const;
	/** Its actor, or null with no boss or no doorway. */
	const ACenizaBossSeal* GetSeal() const { return Seal; }
	/** Enemies the boss called that are still alive. */
	int32 GetSummonCount() const;

	FCenizaBossHud GetHud() const;

	/** For the tests and the debug log. */
	const Ceniza::FGuardian& GetGuardian() const { return Logic; }
	int32 GetShardCount() const { return Shards.Num(); }

#if !UE_BUILD_SHIPPING
	/** Development: writes the state of the fight to the log. */
	void DebugLogState() const;
	/** Development: takes this much health as a blow would (the armour and the fade still count). Returns the damage done. */
	double DebugDamage(double Points);
#endif

	FOnMessage OnMessage;
	/** Its health ran out (it still has to fade). */
	FOnFightOver OnKilled;
	/** It is gone. */
	FOnFightOver OnGone;
	FOnSparks OnSparks;
	/** The barrier shut or opened. */
	FOnSealChanged OnSealChanged;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void RunStep(ACenizaPlayerCharacter& Character);
	/** What follows the events of the fight reported since FirstEvent. */
	void React(const TArray<Ceniza::FLogicEvent>& Events, int32 FirstEvent);
	void Strike(ACenizaPlayerCharacter& Character, const Ceniza::FEnemyStrike& Blow);
	void Show(float DeltaSeconds, double Alpha);
	void RestartPresentation();
	bool IsReduceMotion() const;
	bool IsReduceFlashing() const;
	bool AuthorizeFlash() const;

	/** CenizaBossEncounter.cpp. */
	void StartEncounter(const Ceniza::FGameCatalog& Catalog, const Ceniza::FBossRoomDef& Room, double Floor);
	/** After the step of the boss. */
	void StepEncounter(const ACenizaPlayerCharacter& Character);
	/** Out of the fight by any way: the barrier opens and what was called fades. */
	void ReleaseEncounter();
	void StopEncounter();
	void ApplyEncounter();
#if !UE_BUILD_SHIPPING
	void DebugLogEncounter() const;
#endif

	/** CenizaBossShards.cpp. */
	ACenizaEnemyProjectile* AcquireShardActor();
	void PrewarmShards(int32 Count);
	void ThrowShard(const Ceniza::FProjectileSpawn& Shot);
	void StepShards(ACenizaPlayerCharacter& Character);
	void ShowShards(double Alpha);
	void ReleaseShard(int32 ShardId);
	void ClearShards();

	UPROPERTY(Transient)
	TObjectPtr<ACenizaGuardian> Guardian;

	UPROPERTY(Transient)
	TObjectPtr<ACenizaBossSeal> Seal;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ACenizaEnemyProjectile>> ShardPool;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> ShardShape;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaFeedbackSubsystem> Feedback;

	TWeakObjectPtr<ACenizaPlayerCharacter> Hero;

	Ceniza::FGuardian Logic;
	Ceniza::FGuardianEncounter Encounter;
	Ceniza::FGuardianEncounterOutput EncounterOutput;
	/** Where the boss stands and the floor of its room there. */
	FVector2D BossHome = FVector2D::ZeroVector;
	double RoomFloor = 0.0;
	Ceniza::FGuardianViewParams View;
	Ceniza::FGuardianClipLengths ClipLengths;
	Ceniza::FGuardianAnimator Animator;
	Ceniza::FProjectileField Shards;
	Ceniza::FGuardianOutput Output;
	Ceniza::FFixedStepper Stepper;
	Ceniza::FRng Rng;
	FCenizaGroundTrace ShardGround;
	/** Reused every step: nothing is allocated while fighting once they have grown. */
	TArray<Ceniza::FLogicEvent> StepEvents;
	TArray<Ceniza::FProjectileContact> Contacts;

	double PlayerRadius = 0.0;
	/** Seconds of the fight, to not repeat a message at once. */
	double Clock = 0.0;
	double LastBlockedSaid = 0.0;
	double HitFlashLeft = 0.0;
	int64 StepIndex = 0;
	bool bBlockedSaid = false;
	/** The limiter did not allow the change of light of the strike under way. */
	bool bStrikeCalm = false;
#if !UE_BUILD_SHIPPING
	int32 DebugHitId = 0;
#endif
};
