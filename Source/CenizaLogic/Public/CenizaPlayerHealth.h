#pragma once

#include "CoreMinimal.h"

#include "CenizaLogicEvent.h"

namespace Ceniza
{
	/** Numbers of the player's health (Data/Balance.csv, group Health). Times in seconds, speeds in cm/s. */
	struct FHealthParams
	{
		/** Hearts at the start of the game. */
		int32 StartHearts = 0;
		int32 QuartersPerHeart = 4;
		/** Most hearts the player can ever have. */
		int32 MaxHearts = 20;
		/** After a hit the player cannot be hurt for this long. */
		double InvulnerableAfterHit = 0.0;
		/** Push away from the blow: speed at the start, braking to zero over KnockbackTime. */
		double KnockbackSpeed = 0.0;
		double KnockbackTime = 0.0;
		/** With the "reduced damage" setting a blow does this fraction of its damage (rounded up, at least one quarter). */
		double ReducedDamageFactor = 1.0;
	};

	/** A blow that reaches the player. */
	struct FPlayerBlow
	{
		/** Damage in quarters of heart, before the "reduced damage" setting. */
		double Quarters = 0.0;
		/** Where it comes from (the push goes away from here). */
		FVector2D From = FVector2D::ZeroVector;
		/** Id of the one who hit, for the event. */
		int32 SourceId = INDEX_NONE;
	};

	/** What else decides whether a blow counts now. */
	struct FHurtContext
	{
		FVector2D PlayerPos = FVector2D::ZeroVector;
		/** The "reduced damage" setting. */
		bool bReducedDamage = false;
		/** The roll is in its invulnerable window (FPlayerMotion::IsInvulnerable / FDodge::IsInvulnerable). */
		bool bDodgeInvulnerable = false;
	};

	/**
	 * Health of the player in quarters of heart. A blow takes damage (halved, rounded up, with "reduced damage"), starts
	 * the invulnerability after a hit and a push; the roll's invulnerable window also blocks blows. At zero it reports
	 * PlayerDefeated once. Time is injected through Advance (fixed step).
	 */
	class CENIZALOGIC_API FPlayerHealth
	{
	public:
		/** Full health with StartHearts hearts, alive, nothing pending. */
		void Reset(const FHealthParams& Params);

		/** Alive with that many hearts and that life (a loaded game), nothing pending. Both are kept within the limits. */
		void Restore(const FHealthParams& Params, int32 Hearts, int32 InQuarters);

		/** Full health again with the same hearts (retry after a defeat). Keeps the hearts gained. */
		void Revive();

		/**
		 * Applies a blow. Returns the quarters taken: 0 (nothing changes, no event) if the player is already defeated, is
		 * invulnerable (after a hit or rolling) or the damage is not positive. Reports DamageTaken (Value = quarters taken,
		 * SourceId, TargetId = INDEX_NONE) and, at zero, PlayerDefeated.
		 */
		int32 TakeBlow(
			const FPlayerBlow& Blow, const FHurtContext& Context, const FHealthParams& Params, int64 Step, TArray<FLogicEvent>& Events);

		/** Damage that a blow does once the setting is applied (whole quarters; 0 if the amount is not positive). */
		static int32 ScaleDamage(double Quarters, bool bReducedDamage, const FHealthParams& Params);

		/** Recovers up to Quarters (never above the maximum). Returns what was recovered; 0 if defeated. Reports PlayerHealed. */
		int32 Heal(int32 Quarters, int64 Step, TArray<FLogicEvent>& Events);

		/** Adds a heart container (up to MaxHearts) and fills it. False at the limit. Reports HeartAdded. */
		bool AddHeart(const FHealthParams& Params, int64 Step, TArray<FLogicEvent>& Events);

		/** Nothing hurts for this long from now (the Firm Stone after a potion). Never shortens a protection in course. */
		void Guard(double Seconds);

		/** Advances Dt seconds: invulnerability, protection, push and time since the defeat. */
		void Advance(double Dt);

		/** Velocity of the push now, in cm/s (zero when none). The game layer adds it to the movement. */
		FVector2D GetKnockbackVelocity(const FHealthParams& Params) const;

		/** True if a blow would not count right now. */
		bool IsInvulnerable(bool bDodgeInvulnerable) const
		{
			return IsDefeated() || bDodgeInvulnerable || InvulnerableTime > 0.0 || IsGuarded();
		}

		/** True while the protection of Guard lasts (shown as a steady halo). */
		bool IsGuarded() const { return GuardTime > 0.0; }

		/** Seconds of protection left. */
		double GetGuardTime() const { return GuardTime; }

		bool IsDefeated() const { return bDefeated; }

		int32 GetQuarters() const { return Quarters; }

		int32 GetMaxQuarters() const { return MaxQuarters; }

		/** Hearts (full or partly full) needed to show the maximum. */
		int32 GetHearts(const FHealthParams& Params) const;

		/** Seconds since the defeat (0 while alive). */
		double GetTimeSinceDefeat() const { return DefeatedTime; }

		/** Seconds of invulnerability left after the last hit. */
		double GetInvulnerableTime() const { return InvulnerableTime; }

	private:
		int32 Quarters = 0;
		int32 MaxQuarters = 0;
		double InvulnerableTime = 0.0;
		double GuardTime = 0.0;
		double KnockbackLeft = 0.0;
		FVector2D KnockbackDirection = FVector2D::ZeroVector;
		double DefeatedTime = 0.0;
		bool bDefeated = false;
	};
} // namespace Ceniza
