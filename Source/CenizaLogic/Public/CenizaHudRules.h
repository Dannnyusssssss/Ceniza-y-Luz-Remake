#pragma once

#include "CoreMinimal.h"

/*
 * When each part of what is shown while playing is there: the life dims when there is nothing to watch, the Sparks and what to
 * do next show for a moment when they change, and "HUD always visible" turns all of it off. The game layer says what is so
 * each frame and how long it lasted; nothing here reads a clock.
 */
namespace Ceniza
{
	/** The design's times, in seconds, and strengths. */
	struct FHudTiming
	{
		/** Full life with no fight dims after this long. */
		double VitalsCalm = 5.0;
		double SparksShown = 4.0;
		double ObjectiveShown = 6.0;
		/** A part that goes fades over this long. */
		double Fade = 0.4;
		float DimmedVitals = 0.4f;
		/** The last piece of life when it is low: one slow pulse per period, this much larger at most. */
		double PulsePeriod = 1.25;
		float PulseGrowth = 0.18f;
		/** The pulse of the empty outlines after a shot with no charge. */
		double DryShotPulse = 0.45;
		/** Least time between the starts of two of those pulses: at most two a second. */
		double DryShotGap = 0.5;
	};

	/** Most diamonds the HUD draws, whatever the data says. */
	inline constexpr int32 MaxChargePips = 8;

	/** The charges of Light as diamonds beside the dial of the Pulse. */
	struct FChargePips
	{
		/** Diamonds drawn: none until the Pulse is learnt. */
		int32 Count = 0;
		/** The first ones are whole, the rest only their outline. */
		int32 Filled = 0;
		/** None left in a fight: a shot would not leave, and it is said in words too. */
		bool bSpent = false;
	};

	CENIZALOGIC_API FChargePips GetChargePips(bool bPulseKnown, int32 Charges, int32 Max, bool bInCombat);

	/**
	 * The pulse of the empty outlines when a shot is asked for with no charge. Asking again while one runs does not start
	 * another before DryShotGap has passed. Time is injected.
	 */
	class CENIZALOGIC_API FDryShotCue
	{
	public:
		/**
		 * DryShots: FPulseCharges::GetDryShots. Returns the strength of the pulse now, 0 to 1: one swell, or (bStill: "Reduce
		 * motion" or "Reduce flashing") held at 1 while it lasts.
		 */
		float Update(uint32 DryShots, double Now, bool bStill, const FHudTiming& Timing = FHudTiming());

	private:
		double StartedAt = 0.0;
		uint32 Seen = 0;
		bool bSeen = false;
		bool bStarted = false;
	};

	/** What is so this frame. */
	struct FHudFacts
	{
		int32 Quarters = 0;
		int32 MaxQuarters = 0;
		/** Enemies are close, a wave is on or a boss is up. */
		bool bCombat = false;
		int32 Sparks = 0;
		/** Text key of what to do next; none out of a zone. */
		FName Objective;
		/** Nobody can see the screen (a menu, a journey): the waits stop. */
		bool bHeld = false;
		/** The setting "HUD always visible". */
		bool bAlwaysVisible = false;
	};

	/** How strongly each part shows, from 0 to 1. */
	struct FHudOpacity
	{
		float Vitals = 1.0f;
		float Sparks = 0.0f;
		float Objective = 0.0f;
	};

	/** What the one line under the boss's bar says. */
	enum class EBossLine : uint8
	{
		/** The attack under way. */
		Warning,
		Armor,
		Stagger,
		Stage,
	};

	/** The warning of an attack always wins: it is what has to be read now. The armour also shows on the bar. */
	CENIZALOGIC_API EBossLine PickBossLine(bool bWarning, bool bArmored, bool bStaggered);

	class CENIZALOGIC_API FHudVisibility
	{
	public:
		/** DeltaSeconds since the last call. */
		FHudOpacity Update(const FHudFacts& Facts, double DeltaSeconds, const FHudTiming& Timing = FHudTiming());

		/** What to do next is wanted again (the pause menu closed). */
		void RecallObjective() { bRecall = true; }

		/** As on arriving: everything counts as new. */
		void Reset() { *this = FHudVisibility(); }

	private:
		/** Seconds each part still has. */
		double VitalsLeft = 0.0;
		double SparksLeft = 0.0;
		double ObjectiveLeft = 0.0;
		int32 Quarters = 0;
		int32 MaxQuarters = 0;
		int32 Sparks = 0;
		FName Objective;
		bool bSeen = false;
		bool bRecall = false;
	};

	/** One heart or less, with more than one to lose. */
	CENIZALOGIC_API bool IsLowLife(int32 Quarters, int32 MaxQuarters, int32 QuartersPerHeart);

	/**
	 * Size of the last piece of life when it is low, over its normal one: a slow swell, or (bStill: "Reduce motion" or "Reduce
	 * flashing") the larger size, held.
	 */
	CENIZALOGIC_API float LowLifeScale(double Seconds, bool bStill, const FHudTiming& Timing = FHudTiming());
} // namespace Ceniza
