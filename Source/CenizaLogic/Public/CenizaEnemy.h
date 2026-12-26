#pragma once

#include "CoreMinimal.h"

#include "CenizaEnemyParams.h"
#include "CenizaLogicEvent.h"
#include "CenizaProjectile.h"
#include "CenizaRng.h"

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

	/** What an enemy needs to know in one step. */
	struct FEnemyContext
	{
		FVector2D PlayerPos = FVector2D::ZeroVector;
		double PlayerRadius = 0.0;
		/** With the player defeated enemies stop attacking. */
		bool bPlayerAlive = true;
		/** Room of a boss still standing: the others lose sight of a player inside it, and stay out. Not valid if there is none. */
		FBox2D ClosedRoom{ForceInit};
	};

	/** The attack touches the player at this moment: the game layer decides if it counts (FPlayerHealth) and calls MarkStrikeLanded. */
	struct FEnemyStrike
	{
		/** Damage in quarters of heart. */
		double Damage = 0.0;
		/** Where the blow comes from (the enemy's position). */
		FVector2D From = FVector2D::ZeroVector;
	};

	/** What a step asks of the game layer. */
	struct FEnemyOutput
	{
		bool bStrike = false;
		FEnemyStrike Strike;
		bool bFireProjectile = false;
		FProjectileSpawn Projectile;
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

		/** The real position of the body after the game layer moved it. */
		void SetPosition(const FVector2D& InPosition) { Position = InPosition; }

		/**
		 * One fixed step of Dt seconds. Reports EnemyWindupStarted, EnemyAttackStarted and ProjectileFired through Events;
		 * Out says if the attack touches the player now or a projectile must be created (Out is reset first).
		 */
		void Step(double Dt, const FEnemyContext& Context, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events, FEnemyOutput& Out);

		/**
		 * Takes a blow from the swing SwingId of the player, struck from From. Returns the damage done: 0 (nothing changes)
		 * if it cannot be hit now (appearing or fading), the damage is not positive, or this swing already hit it. Pushes it
		 * (times KnockbackTaken), interrupts it if it is staggerable and not mid-attack, and at zero health starts fading:
		 * EntityDefeated and SparksDropped (Value = sparks, from the rng). Reports HitLanded (Value = damage done).
		 */
		double ReceiveHit(int32 SwingId, double Damage, const FVector2D& From, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events);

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
		/** Chase, circle or place itself, by behaviour. */
		void StepMovement(double Dt, const FEnemyContext& Context, FRng& Rng, double Distance, const FVector2D& ToPlayer, int64 StepIndex,
			TArray<FLogicEvent>& Events);
		void StepCircle(double Distance, const FVector2D& ToPlayer, int64 StepIndex, TArray<FLogicEvent>& Events);
		void StartWindup(const FVector2D& ToPlayer, int64 StepIndex, TArray<FLogicEvent>& Events);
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
		bool bAlerted = false;
		bool bRoaming = false;
		bool bStrikeDone = false;
		bool bCommitted = false;
	};
} // namespace Ceniza
