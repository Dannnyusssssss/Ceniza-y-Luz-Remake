#pragma once

#include "CoreMinimal.h"

#include "CenizaAttackKey.h"
#include "CenizaEnemyParams.h"
#include "CenizaLogicEvent.h"
#include "CenizaProjectile.h"
#include "CenizaRng.h"
#include "CenizaShockwave.h"

namespace Ceniza
{
	/** What an enemy is doing. Spawning -> Idle/Chase -> (Circle) -> Windup -> Active -> Recover -> Chase..., Stagger, Dying -> Dead. */
	enum class EEnemyPhase : uint8
	{
		/** Rising out of the mist: not acting yet and cannot be hit. */
		Spawning,
		/** Has not seen the player. */
		Idle,
		/** Approaches (the Shooter places itself at its preferred distance). */
		Chase,
		/** Circler: walks around the player. */
		Circle,
		/** Visible warning of the attack. */
		Windup,
		/** The attack itself: here it hurts, lunges or fires. */
		Active,
		/** Pause after the attack: the moment to counterattack. */
		Recover,
		/** Interrupted by a hit. */
		Stagger,
		/** Fading into ash. */
		Dying,
		/** Gone: the game layer can remove it. */
		Dead,
	};

	/** What the world knows about the floor an enemy wants to leap to (walls, ledges, where it can walk). */
	class IHopGround
	{
	public:
		/** True if the enemy EnemyId can go straight from From to To over floor it can walk on. */
		virtual bool IsHopClear(int32 EnemyId, const FVector2D& From, const FVector2D& To) const = 0;

	protected:
		~IHopGround() = default;
	};

	/** What an enemy needs to know in one step. */
	struct FEnemyContext
	{
		FVector2D PlayerPos = FVector2D::ZeroVector;
		double PlayerRadius = 0.0;
		/** With the player defeated enemies stop attacking. */
		bool bPlayerAlive = true;
		/** Room of a boss still standing: the others lose sight of a player inside it, and stay out. Not valid if there is none. */
		FBox2D ClosedRoom{ForceInit};
		/** A roll just started at DodgeOrigin: an attack that would reach that point is reported too (FCombatKit). */
		bool bDodgeWindow = false;
		FVector2D DodgeOrigin = FVector2D::ZeroVector;
		/** Where the player looks, for the flanking of the Circler. Without it, it circles. */
		double PlayerYaw = 0.0;
		bool bHasPlayerYaw = false;
		/**
		 * How far from the player a blow of theirs can land (the reach of the Pulse). A wounded roaming enemy keeps its interest
		 * at least that far, so it cannot be shot from where it does not answer. 0 = no such rule.
		 */
		double PlayerReach = 0.0;
		/** For the leap of the Shooter: without it no leap is taken. */
		const IHopGround* Ground = nullptr;
		/** Cracks of the floor: no leap goes over one. */
		TConstArrayView<FBox2D> Cracks;
	};

	/** The attack touches the player at this moment: the game layer decides if it counts (FPlayerHealth) and calls MarkStrikeLanded. */
	struct FEnemyStrike
	{
		/** Damage in quarters of heart. */
		double Damage = 0.0;
		/** Where the blow comes from (the enemy's position). */
		FVector2D From = FVector2D::ZeroVector;
		/** Which attack it is (CenizaAttackKey.h). */
		uint64 Attack = 0;
	};

	/** What a step asks of the game layer. */
	struct FEnemyOutput
	{
		bool bStrike = false;
		/** The attack does not reach the player, but would reach where the roll started (Strike says which attack). */
		bool bNearMiss = false;
		FEnemyStrike Strike;
		bool bFireProjectile = false;
		FProjectileSpawn Projectile;
		/** The Brute sends a stone wave (FShockwaveField). */
		bool bStartWave = false;
		FShockwaveSpawn Wave;
	};

	/**
	 * One enemy: the state machine of its behaviour (Charger, Circler, Brute or Shooter), its health and its push.
	 * Advances in fixed steps and owns no engine state. The logic decides where the enemy WANTS to go (GetVelocity: the
	 * game layer moves the body, with the engine navigation where it can) and the real position comes back in through
	 * SetPosition before each step. It copies its numbers when it is created, so a row of data can change without
	 * touching enemies in play. Yaw 0 looks along +X.
	 */
	class CENIZALOGIC_API FEnemy
	{
	public:
		/**
		 * Creates the enemy. A roaming enemy (one that lives in a zone) starts Idle and waits to see the player; the others
		 * rise from the mist (Spawning) and already know where the player is. HealthFactor scales MaxHealth (at least 1).
		 */
		void Spawn(int32 InId, const FEnemyParams& InParams, const FEnemyRules& InRules, const FVector2D& InPosition, double InYaw,
			bool bInRoaming, double HealthFactor = 1.0);

		/** Right after Spawn, for a roaming one that comes back: it rises out of the mist first, without being alerted. */
		void Rise()
		{
			Phase = EEnemyPhase::Spawning;
			PhaseTime = 0.0;
		}

		/**
		 * Right after Spawn, for one a boss called to its side: the room of the boss is not closed to it and it leaves no sparks.
		 */
		void MarkSummoned() { bSummoned = true; }
		bool IsSummoned() const { return bSummoned; }

		/** Fades into ash without being defeated (the fight that called it is over). Nothing on one already fading or gone. */
		void Vanish();

		/** The player is in the room of a standing boss and this one has no business there. */
		bool IsShutOut(const FEnemyContext& Context) const;

		/** The real position of the body after the game layer moved it. */
		void SetPosition(const FVector2D& InPosition) { Position = InPosition; }

		/**
		 * One fixed step of Dt seconds. Reports EnemyWindupStarted, EnemyAttackStarted and ProjectileFired through Events;
		 * Out says if the attack touches the player now or a projectile must be created (Out is reset first).
		 */
		void Step(double Dt, const FEnemyContext& Context, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events, FEnemyOutput& Out);

		/**
		 * A shot of the Pulse: ReceiveHit, but the front of a Brute takes only part of it and reports PulseResisted.
		 */
		double ReceivePulse(int32 ShotId, double Damage, const FVector2D& From, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events);

		/** True while an attack is under way (warning, harm or recovery): it holds an attack turn. */
		bool IsAttacking() const { return Phase == EEnemyPhase::Windup || Phase == EEnemyPhase::Active || Phase == EEnemyPhase::Recover; }

		/** Counts against the limit of heavy attackers. */
		bool IsHeavy() const { return Params.Behavior == EEnemyBehavior::Brute; }

		/**
		 * True if this enemy would start an attack in the next step, or walk in to start one, were it its turn (CenizaAttackTurns.h).
		 */
		bool WantsAttackTurn(const FEnemyContext& Context) const;

		/** Set by whoever shares out the turns, before each step. An enemy nobody shares turns for attacks when it likes. */
		void SetAttackTurn(bool bTurn) { bHasTurn = bTurn; }
		bool HasAttackTurn() const { return bHasTurn; }

		/** Held back in the last step because it was not its turn: it walks around the player or to its side. */
		bool IsWaitingTurn() const { return bWaiting; }

		/** Seconds without attacking since its last attack (what puts it first in the queue for a turn). */
		double GetTurnWait() const { return TurnWait; }

		/** Draws its place among those that waited as long, once per wait. */
		float GetTurnTicket(FRng& Rng);

		/** The attack under way is the stone wave. */
		bool IsWaveAttack() const { return bWaveAttack && IsAttacking(); }

		/** Where the stone wave goes, fixed when its warning starts. */
		const FVector2D& GetWaveDirection() const { return WaveDirection; }

		/** Leaping back right now. */
		bool IsHopping() const { return HopSteps > 0; }

		/**
		 * Takes a blow from the swing SwingId of the player, struck from From. Returns the damage done: 0 (nothing changes)
		 * if it cannot be hit now (appearing or fading), the damage is not positive, or this swing already hit it. Pushes it
		 * (times KnockbackTaken), interrupts it if it is staggerable and not mid-attack, and at zero health starts fading:
		 * EntityDefeated and SparksDropped (Value = sparks, from the rng). Reports HitLanded (Value = damage done).
		 *
		 * bCounter (the counter-attack of a perfect dodge) staggers anyone, also the heavy ones and mid-attack.
		 */
		double ReceiveHit(int32 SwingId, double Damage, const FVector2D& From, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events,
			bool bCounter = false);

		/** Which attack this is, from the moment it can hurt (0 before the first one). */
		uint64 GetAttackKey() const { return MakeAttackKey(Id, AttackSerial); }

		/** The current attack already reached the player: it does not hurt again until the next one. */
		void MarkStrikeLanded() { bStrikeDone = true; }

		int32 GetId() const { return Id; }

		EEnemyPhase GetPhase() const { return Phase; }

		const FVector2D& GetPosition() const { return Position; }

		/** The blow of this swing already landed here: it takes no other. */
		bool HasTakenSwing(int32 SwingId) const { return SwingId == LastSwingId; }

		double GetYaw() const { return Yaw; }

		/** Facing before the last step (to interpolate the render). */
		double GetPreviousYaw() const { return PreviousYaw; }

		double GetHealth() const { return Health; }

		double GetMaxHealth() const { return MaxHealth; }

		/** Not fading and not gone. */
		bool IsAlive() const { return Phase != EEnemyPhase::Dying && Phase != EEnemyPhase::Dead; }

		/** Can take a hit now. */
		bool IsHittable() const { return Phase != EEnemyPhase::Spawning && IsAlive(); }

		bool IsDead() const { return Phase == EEnemyPhase::Dead; }

		/** Where the enemy wants to move this step, in cm/s: its own movement plus the push it took. */
		FVector2D GetVelocity() const { return MoveVelocity + KnockVelocity; }

		/** Only what the enemy decided (no push), in cm/s. For the walk animation. */
		const FVector2D& GetMoveVelocity() const { return MoveVelocity; }

		/** True while the movement is a committed straight line (lunge or dash): the game layer should not path-find around the player. */
		bool IsMovementCommitted() const { return bCommitted; }

		/** Warning progress 0..1 (0 outside the warning), for the telegraph. */
		double GetWindupProgress() const;

		/** Fade progress 0..1 while dying (1 when gone, 0 otherwise). */
		double GetDissolveProgress() const;

		/** Point of the Brute's slam (marked when the warning starts). */
		const FVector2D& GetSlamPoint() const { return TargetPoint; }

		/** Seconds in the current phase. */
		double GetPhaseTime() const { return PhaseTime; }

		/** Length chosen for the current phase when it varies (circling), else 0. */
		double GetPhaseLength() const { return PhaseLength; }

		/** Direction of circling, +1 or -1. */
		int32 GetOrbit() const { return Orbit; }

		bool IsAlerted() const { return bAlerted; }

		const FEnemyParams& GetParams() const { return Params; }

	private:
		void SetPhase(EEnemyPhase NewPhase, double Length, int64 StepIndex, TArray<FLogicEvent>& Events);
		void FaceToward(const FVector2D& Target, double Dt);
		void EmitEvent(ELogicEventType Type, int64 StepIndex, TArray<FLogicEvent>& Events, float Value) const;
		/** Behaviour with attack turns, flanking, leaps and waves (CenizaEnemyTactics.cpp). */
		double GetEngageDistance() const;
		bool IsWaveReady(double Distance) const;
		bool IsFrontal(const FVector2D& From) const;
		/** Walks as asked and, if something holds it back for a while, turns round (Orbit). */
		void Pace(const FVector2D& Velocity);
		/** Held without a turn: walks around the player at the waiting distance. */
		void StepWait(double Distance, const FVector2D& ToPlayer, FRng& Rng, double KeepDistance);
		void StepFlank(const FEnemyContext& Context, double Distance, const FVector2D& ToPlayer);
		/** True while the leap has the body (it may start in this call). */
		bool StepHop(
			const FEnemyContext& Context, double Distance, const FVector2D& ToPlayer, int64 StepIndex, TArray<FLogicEvent>& Events);
		double GetWindupLength() const;
		double GetRecoverLength() const;

		/** Chase, circle or place itself, by behaviour. */
		void StepMovement(double Dt, const FEnemyContext& Context, FRng& Rng, double Distance, const FVector2D& ToPlayer, int64 StepIndex,
			TArray<FLogicEvent>& Events);
		void StepCircle(double Distance, const FVector2D& ToPlayer, int64 StepIndex, TArray<FLogicEvent>& Events);
		void StartWindup(const FVector2D& ToPlayer, int64 StepIndex, TArray<FLogicEvent>& Events, bool bWave = false);
		/** Windup, Active and Recover. bCanStrike false: the player is down, the attack does no harm. */
		void StepAttack(double Dt, const FEnemyContext& Context, FRng& Rng, double Distance, const FVector2D& ToPlayer, bool bCanStrike,
			int64 StepIndex, TArray<FLogicEvent>& Events, FEnemyOutput& Out);

		FEnemyParams Params;
		FEnemyRules Rules;
		int32 Id = INDEX_NONE;
		EEnemyPhase Phase = EEnemyPhase::Dead;
		FVector2D Position = FVector2D::ZeroVector;
		double Yaw = 0.0;
		double PreviousYaw = 0.0;
		double Health = 0.0;
		double MaxHealth = 0.0;
		double PhaseTime = 0.0;
		double PhaseLength = 0.0;
		FVector2D MoveVelocity = FVector2D::ZeroVector;
		FVector2D KnockVelocity = FVector2D::ZeroVector;
		/** Fixed direction of the lunge or the dash. */
		FVector2D AttackDirection = FVector2D(1.0, 0.0);
		FVector2D TargetPoint = FVector2D::ZeroVector;
		int32 Orbit = 1;
		int32 LastSwingId = 0;
		uint32 AttackSerial = 0;
		bool bAlerted = false;
		bool bRoaming = false;
		bool bSummoned = false;
		bool bStrikeDone = false;
		bool bCommitted = false;
		/* Turns. */
		bool bHasTurn = true;
		bool bWaiting = false;
		bool bWasWaiting = false;
		double TurnWait = 0.0;
		/** Seconds with a turn without starting: too long and it goes to the back of the queue. */
		double TurnHeld = 0.0;
		float TurnTicket = -1.0f;
		/* Pacing: how far it really went since PaceTime began. */
		FVector2D PaceLast = FVector2D::ZeroVector;
		double PaceTime = 0.0;
		double PaceMoved = 0.0;
		double PaceAsked = 0.0;
		/** Flanking: going to the far end of the flank sector. */
		bool bFlankFar = false;
		/* Leap. */
		FVector2D HopVelocity = FVector2D::ZeroVector;
		int32 HopSteps = 0;
		double HopWait = 0.0;
		/* Stone wave. */
		FVector2D WaveDirection = FVector2D(1.0, 0.0);
		double WaveWait = 0.0;
		bool bWaveAttack = false;
	};
} // namespace Ceniza
