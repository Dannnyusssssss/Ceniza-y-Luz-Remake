#include "CenizaHudRules.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	FHudFacts CalmFacts()
	{
		FHudFacts Facts;
		Facts.Quarters = 12;
		Facts.MaxQuarters = 12;
		Facts.Sparks = 30;
		Facts.Objective = TEXT("Objective.Blade");
		return Facts;
	}

	FHudOpacity Run(FHudVisibility& Rules, const FHudFacts& Facts, double Seconds)
	{
		FHudOpacity Result;
		for (double Left = Seconds; Left > 1.0e-6; Left -= 0.1)
		{
			Result = Rules.Update(Facts, FMath::Min(Left, 0.1));
		}
		return Result;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHudRulesHidingTest, "CenizaYLuz.Logic.Hud.HidesByContext", CENIZA_LOGIC_TEST_FLAGS)
bool FHudRulesHidingTest::RunTest(const FString& Parameters)
{
	const FHudTiming Timing;
	FHudVisibility Rules;
	FHudFacts Facts = CalmFacts();
	FHudOpacity Shown = Rules.Update(Facts, 0.0);
	TestTrue(TEXT("On arriving all of it shows"), Shown.Vitals == 1.0f && Shown.Sparks == 1.0f && Shown.Objective == 1.0f);

	Shown = Run(Rules, Facts, 3.9);
	TestEqual(TEXT("Sparks still there before four seconds"), Shown.Sparks, 1.0f);
	Shown = Run(Rules, Facts, 0.8);
	TestEqual(TEXT("Sparks gone"), Shown.Sparks, 0.0f);
	TestEqual(TEXT("Life still full at under five seconds"), Shown.Vitals, 1.0f);
	TestEqual(TEXT("The objective still there under six"), Shown.Objective, 1.0f);
	Shown = Run(Rules, Facts, 2.0);
	TestEqual(TEXT("Full life and no fight: dimmed, not gone"), Shown.Vitals, Timing.DimmedVitals);
	TestEqual(TEXT("The objective went after six seconds"), Shown.Objective, 0.0f);

	Facts.Sparks = 31;
	Shown = Rules.Update(Facts, 0.1);
	TestEqual(TEXT("Sparks come back when they change"), Shown.Sparks, 1.0f);
	TestEqual(TEXT("And only they"), Shown.Objective, 0.0f);

	Facts.Objective = TEXT("Objective.Forest");
	TestEqual(TEXT("A new objective shows"), Rules.Update(Facts, 0.1).Objective, 1.0f);
	Run(Rules, Facts, 10.0);
	Rules.RecallObjective();
	TestEqual(TEXT("Closing the pause brings it back"), Rules.Update(Facts, 0.1).Objective, 1.0f);
	TestEqual(TEXT("Asked once, shown once"), Run(Rules, Facts, 10.0).Objective, 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHudRulesVitalsTest, "CenizaYLuz.Logic.Hud.LifeStaysWhenItMatters", CENIZA_LOGIC_TEST_FLAGS)
bool FHudRulesVitalsTest::RunTest(const FString& Parameters)
{
	const FHudTiming Timing;
	FHudVisibility Rules;
	FHudFacts Facts = CalmFacts();
	Facts.Quarters = 11;
	TestEqual(TEXT("Life missing: never dims"), Run(Rules, Facts, 30.0).Vitals, 1.0f);
	Facts.Quarters = 12;
	TestEqual(TEXT("Just healed: stays a while"), Run(Rules, Facts, 4.5).Vitals, 1.0f);
	TestEqual(TEXT("Then dims"), Run(Rules, Facts, 2.0).Vitals, Timing.DimmedVitals);
	Facts.bCombat = true;
	TestEqual(TEXT("A fight brings it back and keeps it"), Run(Rules, Facts, 30.0).Vitals, 1.0f);
	Facts.bCombat = false;
	TestEqual(TEXT("Five seconds after the fight it is still full"), Run(Rules, Facts, 4.9).Vitals, 1.0f);
	TestEqual(TEXT("Then dims"), Run(Rules, Facts, 2.0).Vitals, Timing.DimmedVitals);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHudRulesHeldTest, "CenizaYLuz.Logic.Hud.WaitsStopWhileHidden", CENIZA_LOGIC_TEST_FLAGS)
bool FHudRulesHeldTest::RunTest(const FString& Parameters)
{
	FHudVisibility Rules;
	FHudFacts Facts = CalmFacts();
	Facts.bHeld = true;
	Run(Rules, Facts, 30.0);
	Facts.bHeld = false;
	TestEqual(TEXT("After a journey the objective has all its time"), Run(Rules, Facts, 5.9).Objective, 1.0f);
	TestEqual(TEXT("And then goes"), Run(Rules, Facts, 1.0).Objective, 0.0f);

	Facts.bAlwaysVisible = true;
	const FHudOpacity Always = Run(Rules, Facts, 60.0);
	TestTrue(TEXT("Always visible turns every hiding off"), Always.Vitals == 1.0f && Always.Sparks == 1.0f && Always.Objective == 1.0f);
	Facts.Objective = NAME_None;
	TestEqual(TEXT("With nothing to do there is nothing to show"), Rules.Update(Facts, 0.1).Objective, 0.0f);

	Rules.Reset();
	Facts = CalmFacts();
	TestEqual(TEXT("After a reset everything counts as new"), Rules.Update(Facts, 0.0).Sparks, 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHudRulesLowLifeTest, "CenizaYLuz.Logic.Hud.LowLife", CENIZA_LOGIC_TEST_FLAGS)
bool FHudRulesLowLifeTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("One heart of three is low"), IsLowLife(4, 12, 4));
	TestTrue(TEXT("A quarter is low"), IsLowLife(1, 12, 4));
	TestFalse(TEXT("More than a heart is not"), IsLowLife(5, 12, 4));
	TestFalse(TEXT("Defeated is not low"), IsLowLife(0, 12, 4));
	TestFalse(TEXT("With a single heart, full is not low"), IsLowLife(4, 4, 4));

	const FHudTiming Timing;
	TestTrue(TEXT("At most one pulse a second"), Timing.PulsePeriod >= 1.0);
	TestEqual(TEXT("Still: held larger"), LowLifeScale(0.0, true), 1.0f + Timing.PulseGrowth);
	TestEqual(TEXT("Still: the same at any moment"), LowLifeScale(0.7, true), LowLifeScale(0.0, true));
	int32 Peaks = 0;
	float Before = LowLifeScale(0.0, false);
	bool bRising = false;
	for (double Time = 0.01; Time <= 10.0; Time += 0.01)
	{
		const float Now = LowLifeScale(Time, false);
		TestTrue(TEXT("Within its bounds"), Now >= 1.0f && Now <= 1.0f + Timing.PulseGrowth + KINDA_SMALL_NUMBER);
		// Two samples may match across a crest: only a real fall or rise changes the direction.
		if (Now > Before)
		{
			bRising = true;
		}
		else if (Now < Before)
		{
			Peaks += bRising ? 1 : 0;
			bRising = false;
		}
		Before = Now;
	}
	TestEqual(TEXT("Eight slow swells in ten seconds"), Peaks, 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHudRulesBossLineTest, "CenizaYLuz.Logic.Hud.BossLine", CENIZA_LOGIC_TEST_FLAGS)
bool FHudRulesBossLineTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Calm: the stage"), PickBossLine(false, false, false) == EBossLine::Stage);
	TestTrue(TEXT("Armoured: how to break it"), PickBossLine(false, true, false) == EBossLine::Armor);
	TestTrue(TEXT("Staggered: hit now"), PickBossLine(false, false, true) == EBossLine::Stagger);
	TestTrue(TEXT("An attack under way comes first"), PickBossLine(true, true, false) == EBossLine::Warning);
	TestTrue(TEXT("Also over a stagger"), PickBossLine(true, false, true) == EBossLine::Warning);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
