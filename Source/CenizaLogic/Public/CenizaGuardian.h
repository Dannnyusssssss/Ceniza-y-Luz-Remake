#pragma once

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"

#include "CenizaEnemy.h"
#include "CenizaGuardianParams.h"
#include "CenizaLogicEvent.h"
#include "CenizaProjectile.h"
#include "CenizaRng.h"

namespace Ceniza
{
	struct FBossRoomDef;

	enum class EGuardianPhase : uint8
	{
		/** Waiting for the player to enter the room. */
		Dormant,
		Awakening,
		/** Comes closer and waits: the next attack is not decided yet. */
		Stalk,
		/** Visible warning of GetAttack(). */
		Windup,
		/** The attack itself. */
		Strike,
		Recover,
		/** Changing to the second stage: covering itself, cannot be hit. */
		Shielding,
		/** Its armour broken: blows count more. */
		Stagger,
		Dying,
		Defeated,
	};

	/** What a step asks of the game layer. */
	struct FGuardianOutput
	{
		bool bStrike = false;
		/** The attack does not reach the player, but would reach where the roll started (Strike says which attack). */
		bool bNearMiss = false;
		FEnemyStrike Strike;
		/** The shards to throw (into an FProjectileField). */
		TArray<FProjectileSpawn, TInlineAllocator<MaxGuardianCount>> Projectiles;

		void Reset()
		{
			bStrike = false;
			bNearMiss = false;
			Strike = FEnemyStrike();
			Projectiles.Reset();
		}
	};

	/**
	 * The Guardian of Crystal: two stages, three attacks in fixed patterns, an armour in the second stage that only the Dash
	 * breaks, and a room it never leaves. It goes back to sleep, whole, if the player leaves. Advances in fixed steps and owns
	 * no engine state; the sparks come from the injected rng. It moves in a straight line (no path finding).
	 */
	class CENIZALOGIC_API FGuardian
	{
	public:
		/** Puts it in its room (bInDefeated: already beaten in the save). The parameters are copied. */
		void Setup(const FGuardianParams& InParams, const FBossRoomDef& Room, bool bInDefeated, int32 InId);

		/** Back to sleep at its place with full health (the player fell or left). Nothing while dying or once defeated. */
		void Reset();

		/** One step of Dt seconds. Out is reset first. DodgeOrigin: where a roll just started, or null (FCombatKit). */
		void Step(double Dt, const FVector2D& PlayerPos, bool bPlayerAlive, int64 StepIndex, TArray<FLogicEvent>& Events,
			FGuardianOutput& Out, const FVector2D* DodgeOrigin = nullptr);

		/**
		 * A blow or a Pulse. HitId tells each swing (positive) or shot (negative) apart, so it counts once. Returns the damage
		 * done: 0 while it cannot be hit or with its armour on (BossBlocked). Reports the change of stage and, at zero health,
		 * EntityDefeated and SparksDropped.
		 */
		double ReceiveHit(int32 HitId, double Damage, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events);

		/**
		 * The player dashed from From to To (call it with each step of the run). True if it broke the armour; Bonus is what the
		 * player's gear adds to that break.
		 */
		bool NotifyDash(const FVector2D& From, const FVector2D& To, int64 StepIndex, TArray<FLogicEvent>& Events,
			const FGuardianBreakBonus& Bonus = FGuardianBreakBonus());

		/** Length of the stagger of the last break (of the data before any). */
		double GetStaggerTime() const { return StaggerTime; }

		EGuardianPhase GetPhase() const { return Phase; }

		/** 1 or 2. */
		int32 GetStage() const { return Stage; }

		double GetHealth() const { return Health; }

		/** For the life bar. */
		double GetHealthFraction() const { return Params.MaxHealth > 0.0 ? FMath::Clamp(Health / Params.MaxHealth, 0.0, 1.0) : 0.0; }

		bool IsArmored() const { return bArmored; }

		/** Seconds left until it covers itself again (0 with the armour on or in the first stage). */
		double GetArmorDownLeft() const { return bArmored ? 0.0 : ArmorDown; }

		/** The attack being warned, done or recovered from. */
		EGuardianAttack GetAttack() const { return Attack; }

		/** Warning done, 0 to 1; 0 outside the warning. */
		double GetWindupProgress() const;

		/** Fade done while dying, 0 to 1 (1 once defeated). */
		double GetDissolveProgress() const;

		/** Where the spikes of the current attack come out (empty for the other attacks). */
		TConstArrayView<FVector2D> GetSpikes() const { return Spikes; }

		const FVector2D& GetPosition() const { return Position; }

		/** Where it stood before the last step (to interpolate the render). */
		const FVector2D& GetPreviousPosition() const { return PreviousPosition; }

		double GetYaw() const { return Yaw; }

		/** Facing before the last step (to interpolate the render). */
		double GetPreviousYaw() const { return PreviousYaw; }

		/** Seconds in the current phase. */
		double GetPhaseTime() const { return Time; }

		int32 GetId() const { return Id; }

		const FBox2D& GetRoom() const { return Room; }

		/** Awake and not defeated: show its life bar. */
		bool IsActive() const { return Phase != EGuardianPhase::Dormant && Phase != EGuardianPhase::Defeated; }

		/** Awake, not changing stage and not fading. */
		bool IsHittable() const;

		const FGuardianParams& GetParams() const { return Params; }

	private:
		void Enter(EGuardianPhase NewPhase);
		void StartAttack(bool bFromAfar, const FVector2D& PlayerPos, int64 StepIndex, TArray<FLogicEvent>& Events);
		/** Notes where the player is, to know the pace it keeps. */
		void TrackPlayer(double Dt, const FVector2D& PlayerPos);
		bool IsFar(double Distance) const;
		void StepStalk(double Dt, const FVector2D& PlayerPos, int64 StepIndex, TArray<FLogicEvent>& Events);
		void StepStrike(const FVector2D& PlayerPos, const FVector2D* DodgeOrigin, bool bPlayerAlive, int64 StepIndex,
			TArray<FLogicEvent>& Events, FGuardianOutput& Out);
		bool ResolveStrike(const FVector2D& PlayerPos, FEnemyStrike& Out) const;
		void ThrowShards(FGuardianOutput& Out) const;
		void FaceToward(const FVector2D& Target, double Dt, double Rate);
		const TArray<EGuardianAttack>& Pattern() const { return Stage == 1 ? Params.Stage1 : Params.Stage2; }
		EGuardianAttack NextAttack() const;
		void Emit(ELogicEventType Type, int64 StepIndex, TArray<FLogicEvent>& Events, float Value = 0.0f) const;

		FGuardianParams Params;
		FBox2D Room{ForceInit};
		FVector2D Home = FVector2D::ZeroVector;
		double HomeYaw = 0.0;
		FVector2D Position = FVector2D::ZeroVector;
		FVector2D PreviousPosition = FVector2D::ZeroVector;
		double Yaw = 0.0;
		double PreviousYaw = 0.0;
		double Health = 0.0;
		double Time = 0.0;
		double ArmorDown = 0.0;
		double StaggerTime = 0.0;
		EGuardianPhase Phase = EGuardianPhase::Dormant;
		EGuardianAttack Attack = EGuardianAttack::Sweep;
		TArray<FVector2D, TInlineAllocator<MaxGuardianCount>> Spikes;
		int32 Id = INDEX_NONE;
		int32 Stage = 1;
		int32 PatternIndex = 0;
		/** Where the far pattern is. */
		int32 FarIndex = 0;
		/** Where the player was in the last steps (a ring), and the pace that makes, in cm/s. */
		TStaticArray<FVector2D, GuardianPaceSteps> Trail{InPlace, FVector2D::ZeroVector};
		int32 TrailNext = 0;
		int32 TrailCount = 0;
		FVector2D PlayerPace = FVector2D::ZeroVector;
		/** The last swing of the Blade and the last shot that landed: one does not let the other count twice. */
		int32 LastSwing = 0;
		int32 LastShot = 0;
		/** Never goes back, so an attack after a reset is not taken for an old one. */
		uint32 AttackSerial = 0;
		bool bArmored = false;
		/** The current attack already did its harm. */
		bool bStruck = false;
	};
} // namespace Ceniza
