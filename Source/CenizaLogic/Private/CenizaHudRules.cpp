#include "CenizaHudRules.h"

namespace Ceniza
{
	namespace
	{
		/** Full while there is time left, then a fade of Timing.Fade: Left goes down to minus the fade. */
		float Strength(double Left, const FHudTiming& Timing)
		{
			if (Left > 0.0)
			{
				return 1.0f;
			}
			return Timing.Fade > 0.0 ? static_cast<float>(FMath::Clamp(1.0 + Left / Timing.Fade, 0.0, 1.0)) : 0.0f;
		}
	} // namespace

	FHudOpacity FHudVisibility::Update(const FHudFacts& Facts, double DeltaSeconds, const FHudTiming& Timing)
	{
		if (!Facts.bHeld)
		{
			const double Passed = FMath::Max(DeltaSeconds, 0.0);
			const auto Spend = [Passed, &Timing](double& Left) { Left = FMath::Max(Left - Passed, -Timing.Fade); };
			Spend(VitalsLeft);
			Spend(SparksLeft);
			Spend(ObjectiveLeft);
		}

		// What changed (all of it, the first time) starts its wait again.
		const bool bMissing = Facts.Quarters < Facts.MaxQuarters;
		if (!bSeen || Facts.Quarters != Quarters || Facts.MaxQuarters != MaxQuarters || bMissing || Facts.bCombat)
		{
			VitalsLeft = Timing.VitalsCalm;
		}
		if (!bSeen || Facts.Sparks != Sparks)
		{
			SparksLeft = Timing.SparksShown;
		}
		if (!bSeen || Facts.Objective != Objective || bRecall)
		{
			ObjectiveLeft = Timing.ObjectiveShown;
		}
		Quarters = Facts.Quarters;
		MaxQuarters = Facts.MaxQuarters;
		Sparks = Facts.Sparks;
		Objective = Facts.Objective;
		bSeen = true;
		bRecall = false;

		FHudOpacity Result;
		if (Facts.bAlwaysVisible)
		{
			Result.Sparks = 1.0f;
			Result.Objective = Facts.Objective.IsNone() ? 0.0f : 1.0f;
			return Result;
		}
		Result.Vitals = FMath::Lerp(Timing.DimmedVitals, 1.0f, Strength(VitalsLeft, Timing));
		Result.Sparks = Strength(SparksLeft, Timing);
		Result.Objective = Facts.Objective.IsNone() ? 0.0f : Strength(ObjectiveLeft, Timing);
		return Result;
	}

	EBossLine PickBossLine(bool bWarning, bool bArmored, bool bStaggered)
	{
		if (bWarning)
		{
			return EBossLine::Warning;
		}
		return bArmored ? EBossLine::Armor : (bStaggered ? EBossLine::Stagger : EBossLine::Stage);
	}

	FChargePips GetChargePips(bool bPulseKnown, int32 Charges, int32 Max, bool bInCombat)
	{
		FChargePips Pips;
		Pips.Count = bPulseKnown ? FMath::Clamp(Max, 0, MaxChargePips) : 0;
		Pips.Filled = FMath::Clamp(Charges, 0, Pips.Count);
		Pips.bSpent = bInCombat && Pips.Count > 0 && Pips.Filled == 0;
		return Pips;
	}

	float FDryShotCue::Update(uint32 DryShots, double Now, bool bStill, const FHudTiming& Timing)
	{
		// What was counted before the first look, or by another character, is nothing new.
		const bool bAsked = bSeen && DryShots > Seen;
		Seen = DryShots;
		bSeen = true;
		if (bAsked && (!bStarted || Now - StartedAt >= Timing.DryShotGap))
		{
			StartedAt = Now;
			bStarted = true;
		}
		const double Age = Now - StartedAt;
		if (!bStarted || Age < 0.0 || Age >= Timing.DryShotPulse)
		{
			return 0.0f;
		}
		return bStill ? 1.0f : static_cast<float>(FMath::Sin(UE_DOUBLE_PI * Age / Timing.DryShotPulse));
	}

	bool IsLowLife(int32 Quarters, int32 MaxQuarters, int32 QuartersPerHeart)
	{
		return Quarters > 0 && Quarters <= QuartersPerHeart && MaxQuarters > QuartersPerHeart;
	}

	float LowLifeScale(double Seconds, bool bStill, const FHudTiming& Timing)
	{
		if (bStill || Timing.PulsePeriod <= 0.0)
		{
			return 1.0f + Timing.PulseGrowth;
		}
		const double Turn = 2.0 * UE_DOUBLE_PI * FMath::Fmod(Seconds, Timing.PulsePeriod) / Timing.PulsePeriod;
		return 1.0f + Timing.PulseGrowth * static_cast<float>(0.5 - 0.5 * FMath::Cos(Turn));
	}
} // namespace Ceniza
