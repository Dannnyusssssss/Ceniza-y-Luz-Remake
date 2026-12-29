#pragma once

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"

#include "CenizaCharges.h"
#include "CenizaLogicEvent.h"

namespace Ceniza
{
	struct FPulseHit;

	/** Numbers of the perfect dodge (Data/Balance.csv, group PerfectDodge). */
	struct FPerfectDodgeParams
	{
		/** An attack that would land this soon after the roll starts was dodged perfectly, in seconds. */
		double Window = 0.0;
		/** Short freeze that marks it (none with "Reduce motion" or "Reduce flashing"), in seconds. */
		double HitStop = 0.0;
	};

	/** Numbers of the counter-attack a perfect dodge gives (Data/Balance.csv, group Counter). */
	struct FCounterParams
	{
		/** How long it waits to be used, in seconds. */
		double Duration = 0.0;
		double DamageFactor = 1.0;
	};

	/** Everything the player's fighting tools need from the data. */
	struct FCombatKitParams
	{
		FChargeParams Charges;
		FPerfectDodgeParams PerfectDodge;
		FCounterParams Counter;
	};

	/** What is going on around the player in one step. */
	struct FCombatFacts
	{
		/** An enemy that is alive has noticed the player. */
		bool bEnemyAlerted = false;
		/** A wave of the arena is on. */
		bool bWaveFighting = false;
		/** The boss is awake and has not fallen. */
		bool bBossFighting = false;
	};

	/** The one rule of "there is a fight": for the charges and for the HUD. */
	inline bool IsCombatAlert(const FCombatFacts& Facts)
	{
		return Facts.bEnemyAlerted || Facts.bWaveFighting || Facts.bBossFighting;
	}

	/**
	 * The player's fighting tools: the charges of Light, the perfect dodge and the counter-attack it gives. Advances in fixed
	 * steps and owns no engine state; no allocation while playing.
	 *
	 * Perfect dodge: an attack that reaches the player, or the point where the roll started, within Window of that start.
	 * Each attack (CenizaAttackKey.h) is rewarded once: charges and a counter-attack. The counter is spent by the first swing
	 * of the Blade that hurts a foe; that whole swing hits harder and staggers whoever it reaches.
	 */
	class CENIZALOGIC_API FCombatKit
	{
	public:
		/** New numbers (a talisman): what is held stays. */
		void SetParams(const FCombatKitParams& InParams);

		/** A new zone or coming back after falling: full charges, no counter, nothing remembered. */
		void Reset();

		/** Resting at a beacon. */
		void Rest() { Charges.Refill(); }

		/** One step, before the player's own. */
		void Advance(double Dt, const FCombatFacts& Facts);

		bool IsInCombat() const { return Charges.IsInCombat(); }

		const FPulseCharges& GetCharges() const { return Charges; }

		/** For the Pulse to take from (FAbilityIntent::Charges). */
		FPulseCharges& GetMutableCharges() { return Charges; }

		/** A shot of the Pulse reached something: a foe keeps the fight on, a torch or a prism gives the charge back. */
		void NotifyPulseHit(const FPulseHit& Hit);

		/** A roll started at Origin. */
		void NotifyDodgeStarted(const FVector2D& Origin);

		/** True while an attack dodged now is perfect; Out is where the roll started. */
		bool GetDodgeOrigin(FVector2D& Out) const;

		/**
		 * The attack Key would have reached the player. Rewards it if the window is open and it was not rewarded yet, and
		 * reports PerfectDodge. True if it rewarded.
		 */
		bool NotifyAttackDodged(uint64 Key, int64 Step, TArray<FLogicEvent>& Events);

		bool IsCounterReady() const { return CounterLeft > 0.0; }
		double GetCounterSecondsLeft() const { return CounterLeft; }
		/** 1 just won, 0 gone. */
		double GetCounterFractionLeft() const;

		/** The swing SwingId carries the counter-attack: its blow staggers. */
		bool IsCounterBlow(int32 SwingId) const { return CounterLeft > 0.0 || SwingId == CounterSwing; }

		/** What the damage of the swing SwingId is multiplied by. */
		double GetBladeFactor(int32 SwingId) const { return IsCounterBlow(SwingId) ? Params.Counter.DamageFactor : 1.0; }

		/** The swing SwingId hurt a foe (not the practice dummy): it spends the counter and counts toward a charge. */
		void NotifyBladeHit(int32 SwingId);

		const FCombatKitParams& GetParams() const { return Params; }

	private:
		/** Attacks already rewarded, forgotten after a while (no attack lasts that long, and ids come back). */
		struct FRewarded
		{
			uint64 Key = 0;
			double Age = 0.0;
		};
		static constexpr int32 RememberedAttacks = 16;

		FCombatKitParams Params;
		FPulseCharges Charges;
		TStaticArray<FRewarded, RememberedAttacks> Rewarded;
		FVector2D DodgeOrigin = FVector2D::ZeroVector;
		double SinceDodge = 0.0;
		double CounterLeft = 0.0;
		int32 NextRewarded = 0;
		/** The swing that spent the counter: the whole swing keeps it. Swings start at 1. */
		int32 CounterSwing = 0;
		bool bDodged = false;
	};
} // namespace Ceniza
