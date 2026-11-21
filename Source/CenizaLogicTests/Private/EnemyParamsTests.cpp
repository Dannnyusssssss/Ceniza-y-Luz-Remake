#include "CenizaCombatTestSupport.h"
#include "CenizaEnemyParams.h"
#include "CenizaTestFlags.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyBehaviorParseTest, "CenizaYLuz.Logic.EnemyParams.ParseBehavior", CENIZA_LOGIC_TEST_FLAGS)
bool FEnemyBehaviorParseTest::RunTest(const FString& Parameters)
{
	EEnemyBehavior Behavior = EEnemyBehavior::Charger;
	TestTrue(TEXT("Charger"), TryParseEnemyBehavior(TEXT("Charger"), Behavior));
	TestEqual(TEXT("Charger value"), Behavior, EEnemyBehavior::Charger);
	TestTrue(TEXT("Circler"), TryParseEnemyBehavior(TEXT("Circler"), Behavior));
	TestEqual(TEXT("Circler value"), Behavior, EEnemyBehavior::Circler);
	TestTrue(TEXT("Brute, any case, with spaces"), TryParseEnemyBehavior(TEXT("  bRuTe "), Behavior));
	TestEqual(TEXT("Brute value"), Behavior, EEnemyBehavior::Brute);
	TestTrue(TEXT("Shooter"), TryParseEnemyBehavior(TEXT("SHOOTER"), Behavior));
	TestEqual(TEXT("Shooter value"), Behavior, EEnemyBehavior::Shooter);

	TestFalse(TEXT("Unknown is refused"), TryParseEnemyBehavior(TEXT("Flyer"), Behavior));
	TestFalse(TEXT("Empty is refused"), TryParseEnemyBehavior(TEXT(""), Behavior));
	TestEqual(TEXT("A refused cell leaves the value alone"), Behavior, EEnemyBehavior::Shooter);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyParamsValidTest, "CenizaYLuz.Logic.EnemyParams.Validation", CENIZA_LOGIC_TEST_FLAGS)
bool FEnemyParamsValidTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Charger test data is valid"), IsEnemyParamsValid(CenizaTest::ChargerParams()));
	TestTrue(TEXT("Circler test data is valid"), IsEnemyParamsValid(CenizaTest::CirclerParams()));
	TestTrue(TEXT("Brute test data is valid"), IsEnemyParamsValid(CenizaTest::BruteParams()));
	TestTrue(TEXT("Shooter test data is valid"), IsEnemyParamsValid(CenizaTest::ShooterParams()));
	TestTrue(TEXT("The rules are valid"), IsEnemyRulesValid(CenizaTest::EnemyRules()));

	FEnemyParams NoHealth = CenizaTest::ChargerParams();
	NoHealth.MaxHealth = 0.0;
	TestFalse(TEXT("Without health"), IsEnemyParamsValid(NoHealth));
	FEnemyParams NegativeWindup = CenizaTest::ChargerParams();
	NegativeWindup.Windup = -0.1;
	TestFalse(TEXT("Negative warning"), IsEnemyParamsValid(NegativeWindup));
	FEnemyParams NaN = CenizaTest::ChargerParams();
	NaN.Speed = std::numeric_limits<double>::quiet_NaN();
	TestFalse(TEXT("Not a number"), IsEnemyParamsValid(NaN));
	FEnemyParams Sparks = CenizaTest::ChargerParams();
	Sparks.SparksMin = 5;
	Sparks.SparksMax = 2;
	TestFalse(TEXT("Sparks range reversed"), IsEnemyParamsValid(Sparks));

	FEnemyParams NoLunge = CenizaTest::ChargerParams();
	NoLunge.LungeSpeed = 0.0;
	TestFalse(TEXT("A Charger needs a lunge"), IsEnemyParamsValid(NoLunge));
	FEnemyParams BadCircle = CenizaTest::CirclerParams();
	BadCircle.CircleTimeMax = 1.0;
	TestFalse(TEXT("A Circler with max time below min time"), IsEnemyParamsValid(BadCircle));
	FEnemyParams NoSlam = CenizaTest::BruteParams();
	NoSlam.SlamReach = 0.0;
	TestFalse(TEXT("A Brute needs a slam"), IsEnemyParamsValid(NoSlam));
	FEnemyParams BadRange = CenizaTest::ShooterParams();
	BadRange.PreferredRangeMax = 100.0;
	TestFalse(TEXT("A Shooter with max range below min range"), IsEnemyParamsValid(BadRange));
	FEnemyParams NoProjectile = CenizaTest::ShooterParams();
	NoProjectile.ProjectileSpeed = 0.0;
	TestFalse(TEXT("A Shooter needs a projectile"), IsEnemyParamsValid(NoProjectile));

	FEnemyRules BadRules = CenizaTest::EnemyRules();
	BadRules.LoseInterestFactor = 0.5;
	TestFalse(TEXT("Losing interest before DetectRange makes no sense"), IsEnemyRulesValid(BadRules));
	BadRules = CenizaTest::EnemyRules();
	BadRules.TurnRate = 0.0;
	TestFalse(TEXT("An enemy that cannot turn"), IsEnemyRulesValid(BadRules));

	// The movement constants that came from the web version are rules too; a default set is valid and each one is checked.
	TestTrue(TEXT("The default movement constants are valid"), IsEnemyRulesValid(FEnemyRules()));
	BadRules = CenizaTest::EnemyRules();
	BadRules.ApproachKeepFraction = 1.5;
	TestFalse(TEXT("Stopping beyond the attack range"), IsEnemyRulesValid(BadRules));
	BadRules = CenizaTest::EnemyRules();
	BadRules.CircleSmoothing = 0.0;
	TestFalse(TEXT("No smoothing distance"), IsEnemyRulesValid(BadRules));
	BadRules = CenizaTest::EnemyRules();
	BadRules.MuzzleGap = -1.0;
	TestFalse(TEXT("A negative muzzle gap"), IsEnemyRulesValid(BadRules));
	BadRules = CenizaTest::EnemyRules();
	BadRules.ReducedFadeShare = 0.0;
	TestFalse(TEXT("A reduced fade that takes no time"), IsEnemyRulesValid(BadRules));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSparkCountTest, "CenizaYLuz.Logic.Sparks.CountInRange", CENIZA_LOGIC_TEST_FLAGS)
bool FSparkCountTest::RunTest(const FString& Parameters)
{
	const FEnemyParams Circler = CenizaTest::CirclerParams();
	FRng Rng(42);
	int32 Seen[8] = {};
	for (int32 Index = 0; Index < 300; ++Index)
	{
		const int32 Count = RollSparkCount(Circler, Rng);
		TestTrue(TEXT("Always in [3, 5]"), Count >= 3 && Count <= 5);
		if (Count >= 0 && Count < 8)
		{
			++Seen[Count];
		}
	}
	TestTrue(TEXT("Every value in the range comes up"), Seen[3] > 0 && Seen[4] > 0 && Seen[5] > 0);

	// Reproducible with the same seed.
	FRng A(7);
	FRng B(7);
	for (int32 Index = 0; Index < 20; ++Index)
	{
		TestEqual(TEXT("Same seed, same sparks"), RollSparkCount(Circler, A), RollSparkCount(Circler, B));
	}

	FEnemyParams Exact = Circler;
	Exact.SparksMin = 4;
	Exact.SparksMax = 4;
	TestEqual(TEXT("A single value"), RollSparkCount(Exact, A), 4);
	FEnemyParams None = Circler;
	None.SparksMin = 0;
	None.SparksMax = 0;
	TestEqual(TEXT("None"), RollSparkCount(None, A), 0);
	FEnemyParams Reversed = Circler;
	Reversed.SparksMin = 5;
	Reversed.SparksMax = 2;
	TestEqual(TEXT("A reversed range gives the minimum"), RollSparkCount(Reversed, A), 5);
	FEnemyParams Negative = Circler;
	Negative.SparksMin = -3;
	Negative.SparksMax = 1;
	for (int32 Index = 0; Index < 50; ++Index)
	{
		TestTrue(TEXT("Never negative"), RollSparkCount(Negative, A) >= 0);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
