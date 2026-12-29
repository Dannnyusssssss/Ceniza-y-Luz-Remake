#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** Numbers of the charges of Light (Data/Balance.csv, group Charges). */
	struct FChargeParams
	{
		int32 Max = 0;
		/** Blows of the Blade that give one charge back. */
		int32 HitsPerCharge = 0;
		/** Charges given by a perfect dodge. */
		int32 PerfectDodgeGain = 0;
		/** Seconds without a fight after which the charges are full again. */
		double CalmRefillDelay = 0.0;
	};

	/**
	 * The charges of Light. Out of a fight the Pulse is free and the charges are full; in a fight each shot takes one. A
	 * fight starts with an alert (IsCombatAlert) or with a shot that reaches a foe, and ends CalmRefillDelay seconds after
	 * the last of them, when the charges are full again. Time is injected.
	 */
	class CENIZALOGIC_API FPulseCharges
	{
	public:
		/** New numbers (a talisman). Keeps what is held, never above the new Max; out of a fight it is full. */
		void SetParams(const FChargeParams& InParams);

		/** Full and out of a fight (a new zone, coming back after falling). */
		void Reset();

		/** Resting at a beacon: full again. */
		void Refill();

		/** One step. bAlert: something is fighting the player now. */
		void Advance(double Dt, bool bAlert);

		/** The Pulse reached a foe: the fight is on, whether or not it has noticed yet. */
		void NotifyFoeStruck();

		/** A swing of the Blade hurt a foe. Each swing counts once; with the charges full nothing is saved up. */
		void NotifyBladeHit(int32 SwingId);

		/** Charges given back (a perfect dodge), never above Max. */
		void Gain(int32 Amount);

		bool IsInCombat() const { return bFighting; }

		/** A shot may leave now: free out of a fight, else with a charge. */
		bool CanFire() const { return !bFighting || Charges > 0; }

		/** A shot leaves: in a fight it takes a charge. True if it took one (FCombatKit may give it back). */
		bool SpendForShot();

		/** The shot that took a charge lit a torch or turned a prism. */
		void Refund() { Gain(1); }

		/** A shot was asked for with no charge: the HUD says so. */
		void NotifyDryShot() { ++DryShots; }

		int32 Get() const { return Charges; }
		int32 GetMax() const { return Params.Max; }
		/** Blows counted toward the next charge. */
		int32 GetHits() const { return Hits; }
		/** Counts every shot asked for with no charge: the HUD reacts when it changes. */
		uint32 GetDryShots() const { return DryShots; }

		const FChargeParams& GetParams() const { return Params; }

	private:
		FChargeParams Params;
		double Calm = 0.0;
		int32 Charges = 0;
		int32 Hits = 0;
		int32 LastSwing = 0;
		uint32 DryShots = 0;
		bool bFighting = false;
	};
} // namespace Ceniza
