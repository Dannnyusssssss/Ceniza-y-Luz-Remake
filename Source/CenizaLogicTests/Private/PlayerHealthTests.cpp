#include "CenizaCombatTestSupport.h"
#include "CenizaDodge.h"
#include "CenizaPlayerHealth.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	const FHurtContext Plain;

	FPlayerBlow Blow(double Quarters, const FVector2D& From = FVector2D(-100.0, 0.0))
	{
		FPlayerBlow B;
		B.Quarters = Quarters;
		B.From = From;
		B.SourceId = 9;
		return B;
	}

	void Advance(FPlayerHealth& Health, int32 Steps)
	{
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			Health.Advance(FixedStepSeconds);
		}
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHealthStartTest, "CenizaYLuz.Logic.Health.StartAndDamage", CENIZA_LOGIC_TEST_FLAGS)
bool FHealthStartTest::RunTest(const FString& Parameters)
{
	const FHealthParams Params = CenizaTest::HealthParams();
	FPlayerHealth Health;
	Health.Reset(Params);
	TArray<FLogicEvent> Events;
	TestEqual(TEXT("Four hearts of four quarters"), Health.GetQuarters(), 16);
	TestEqual(TEXT("The maximum is the same"), Health.GetMaxQuarters(), 16);
	TestEqual(TEXT("Four hearts"), Health.GetHearts(Params), 4);
	TestFalse(TEXT("Alive"), Health.IsDefeated());

	TestEqual(TEXT("A blow of 2 quarters takes 2"), Health.TakeBlow(Blow(2.0), Plain, Params, 5, Events), 2);
	TestEqual(TEXT("14 left"), Health.GetQuarters(), 14);
	TestEqual(TEXT("One damage event"), CenizaTest::CountEventsOf(Events, ELogicEventType::DamageTaken), 1);
	TestEqual(TEXT("It carries the quarters"), Events[0].Value, 2.0f);
	TestEqual(TEXT("The source"), Events[0].SourceId, 9);
	TestEqual(TEXT("And the step"), Events[0].Step, static_cast<int64>(5));

	// Parameters of the data change the start: 6 hearts of 2 quarters.
	FHealthParams Other = Params;
	Other.StartHearts = 6;
	Other.QuartersPerHeart = 2;
	FPlayerHealth Six;
	Six.Reset(Other);
	TestEqual(TEXT("Six hearts of two quarters"), Six.GetMaxQuarters(), 12);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHealthInvulnerabilityTest, "CenizaYLuz.Logic.Health.InvulnerableAfterHit", CENIZA_LOGIC_TEST_FLAGS)
bool FHealthInvulnerabilityTest::RunTest(const FString& Parameters)
{
	const FHealthParams Params = CenizaTest::HealthParams();
	FPlayerHealth Health;
	Health.Reset(Params);
	TArray<FLogicEvent> Events;
	TestEqual(TEXT("First blow"), Health.TakeBlow(Blow(1.0), Plain, Params, 1, Events), 1);
	TestTrue(TEXT("Invulnerable after the hit"), Health.IsInvulnerable(false));

	TestEqual(TEXT("A second blow right away does nothing"), Health.TakeBlow(Blow(4.0), Plain, Params, 2, Events), 0);
	TestEqual(TEXT("Health did not change"), Health.GetQuarters(), 15);
	TestEqual(TEXT("And it reported nothing"), Events.Num(), 1);

	Advance(Health, 59);
	TestTrue(TEXT("Still invulnerable just before the second ends"), Health.IsInvulnerable(false));
	Advance(Health, 2);
	TestFalse(TEXT("Vulnerable again after one second"), Health.IsInvulnerable(false));
	TestEqual(TEXT("A new blow counts"), Health.TakeBlow(Blow(1.0), Plain, Params, 70, Events), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHealthReducedDamageTest, "CenizaYLuz.Logic.Health.ReducedDamage", CENIZA_LOGIC_TEST_FLAGS)
bool FHealthReducedDamageTest::RunTest(const FString& Parameters)
{
	const FHealthParams Params = CenizaTest::HealthParams();
	TestEqual(TEXT("Normal: 3 stays 3"), FPlayerHealth::ScaleDamage(3.0, false, Params), 3);
	TestEqual(TEXT("Reduced: 3 becomes 2 (half, rounded up)"), FPlayerHealth::ScaleDamage(3.0, true, Params), 2);
	TestEqual(TEXT("Reduced: 6 becomes 3"), FPlayerHealth::ScaleDamage(6.0, true, Params), 3);
	TestEqual(TEXT("Reduced: 1 stays 1, never 0"), FPlayerHealth::ScaleDamage(1.0, true, Params), 1);
	TestEqual(TEXT("Reduced: 2 becomes 1"), FPlayerHealth::ScaleDamage(2.0, true, Params), 1);
	TestEqual(TEXT("No damage stays none"), FPlayerHealth::ScaleDamage(0.0, true, Params), 0);
	TestEqual(TEXT("Negative damage is none"), FPlayerHealth::ScaleDamage(-3.0, false, Params), 0);
	TestEqual(TEXT("Not a number is none"), FPlayerHealth::ScaleDamage(std::numeric_limits<double>::quiet_NaN(), false, Params), 0);

	FHealthParams Zero = Params;
	Zero.ReducedDamageFactor = 0.0;
	TestEqual(TEXT("Even a factor of zero leaves one quarter"), FPlayerHealth::ScaleDamage(6.0, true, Zero), 1);

	FPlayerHealth Normal;
	Normal.Reset(Params);
	FPlayerHealth Reduced;
	Reduced.Reset(Params);
	TArray<FLogicEvent> Events;
	FHurtContext Gentle;
	Gentle.bReducedDamage = true;
	Normal.TakeBlow(Blow(6.0), Plain, Params, 1, Events);
	Reduced.TakeBlow(Blow(6.0), Gentle, Params, 1, Events);
	TestEqual(TEXT("Normal damage: 16 - 6"), Normal.GetQuarters(), 10);
	TestEqual(TEXT("Reduced damage: 16 - 3"), Reduced.GetQuarters(), 13);
	TestEqual(TEXT("The event carries what was really taken"), Events.Last().Value, 3.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHealthDodgeTest, "CenizaYLuz.Logic.Health.InvulnerableWhileRolling", CENIZA_LOGIC_TEST_FLAGS)
bool FHealthDodgeTest::RunTest(const FString& Parameters)
{
	const FHealthParams Params = CenizaTest::HealthParams();
	const FDodgeParams DodgeParams = CenizaTest::DodgeParams();
	FPlayerHealth Health;
	Health.Reset(Params);
	FDodge Dodge;
	TArray<FLogicEvent> Events;
	Dodge.TryStart(FVector2D(1.0, 0.0), 1, Events);
	Events.Reset();

	FHurtContext Rolling;
	// Before the window opens (0.04 s) the roll does not protect.
	TestFalse(TEXT("Not protected at the very start"), Dodge.IsInvulnerable(DodgeParams));
	for (int32 Index = 0; Index < 6; ++Index)
	{
		Dodge.Advance(FixedStepSeconds, DodgeParams, 2 + Index, Events);
	}
	Rolling.bDodgeInvulnerable = Dodge.IsInvulnerable(DodgeParams);
	TestTrue(TEXT("Protected inside the window"), Rolling.bDodgeInvulnerable);
	TestEqual(TEXT("The blow does nothing"), Health.TakeBlow(Blow(4.0), Rolling, Params, 8, Events), 0);
	TestEqual(TEXT("Health intact"), Health.GetQuarters(), 16);
	TestEqual(TEXT("The roll does not start the invulnerability after a hit"), Health.GetInvulnerableTime(), 0.0);
	TestTrue(TEXT("IsInvulnerable reflects the roll"), Health.IsInvulnerable(true));

	// After the window (0.32 s) a blow counts, even though the roll goes on until 0.42 s.
	for (int32 Index = 0; Index < 15; ++Index)
	{
		Dodge.Advance(FixedStepSeconds, DodgeParams, 10 + Index, Events);
	}
	Rolling.bDodgeInvulnerable = Dodge.IsInvulnerable(DodgeParams);
	TestFalse(TEXT("The window is over"), Rolling.bDodgeInvulnerable);
	TestTrue(TEXT("But the roll is still on"), Dodge.IsDodging());
	TestEqual(TEXT("The blow counts"), Health.TakeBlow(Blow(4.0), Rolling, Params, 30, Events), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHealthDefeatTest, "CenizaYLuz.Logic.Health.DefeatAndRetry", CENIZA_LOGIC_TEST_FLAGS)
bool FHealthDefeatTest::RunTest(const FString& Parameters)
{
	const FHealthParams Params = CenizaTest::HealthParams();
	FPlayerHealth Health;
	Health.Reset(Params);
	TArray<FLogicEvent> Events;
	Health.TakeBlow(Blow(10.0), Plain, Params, 1, Events);
	Advance(Health, 61);
	TestEqual(TEXT("6 left"), Health.GetQuarters(), 6);

	TestEqual(TEXT("A blow bigger than what is left takes only what is left"), Health.TakeBlow(Blow(50.0), Plain, Params, 100, Events), 6);
	TestEqual(TEXT("Zero health"), Health.GetQuarters(), 0);
	TestTrue(TEXT("Defeated"), Health.IsDefeated());
	TestEqual(TEXT("Defeated once"), CenizaTest::CountEventsOf(Events, ELogicEventType::PlayerDefeated), 1);
	TestEqual(TEXT("The defeat event is last"), Events.Last().Type, ELogicEventType::PlayerDefeated);

	Advance(Health, 61);
	TestEqual(TEXT("No more blows once defeated"), Health.TakeBlow(Blow(4.0), Plain, Params, 200, Events), 0);
	TestEqual(TEXT("Still one defeat event"), CenizaTest::CountEventsOf(Events, ELogicEventType::PlayerDefeated), 1);
	TestEqual(TEXT("A defeated player is not healed"), Health.Heal(4, 201, Events), 0);
	TestTrue(TEXT("The time since the defeat counts"), FMath::IsNearlyEqual(Health.GetTimeSinceDefeat(), 61.0 * FixedStepSeconds, 1e-6));
	TestEqual(TEXT("There is no push after the defeat"), Health.GetKnockbackVelocity(Params).Size(), 0.0);

	Health.Revive();
	TestFalse(TEXT("Alive again"), Health.IsDefeated());
	TestEqual(TEXT("With full health"), Health.GetQuarters(), 16);
	TestFalse(TEXT("Without leftover invulnerability"), Health.IsInvulnerable(false));
	TestEqual(TEXT("Time since the defeat is cleared"), Health.GetTimeSinceDefeat(), 0.0);
	TestEqual(TEXT("It can be hurt again"), Health.TakeBlow(Blow(1.0), Plain, Params, 300, Events), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHealthKnockbackTest, "CenizaYLuz.Logic.Health.Knockback", CENIZA_LOGIC_TEST_FLAGS)
bool FHealthKnockbackTest::RunTest(const FString& Parameters)
{
	const FHealthParams Params = CenizaTest::HealthParams();
	FPlayerHealth Health;
	Health.Reset(Params);
	TArray<FLogicEvent> Events;
	TestEqual(TEXT("No push before a blow"), Health.GetKnockbackVelocity(Params).Size(), 0.0);

	FHurtContext Context;
	Context.PlayerPos = FVector2D(0.0, 0.0);
	Health.TakeBlow(Blow(1.0, FVector2D(-200.0, 0.0)), Context, Params, 1, Events);
	const FVector2D Start = Health.GetKnockbackVelocity(Params);
	TestEqual(TEXT("It pushes away from the blow (+X)"), Start.X, 700.0, 1e-6);
	TestEqual(TEXT("Without sideways drift"), Start.Y, 0.0, 1e-6);

	Advance(Health, 6);
	const double Mid = Health.GetKnockbackVelocity(Params).Size();
	TestTrue(TEXT("It brakes"), Mid < 700.0 && Mid > 0.0);
	Advance(Health, 8);
	TestEqual(TEXT("It stops after the knockback time"), Health.GetKnockbackVelocity(Params).Size(), 0.0);

	// A blow from the very same point pushes backwards (-X) instead of failing on a zero direction.
	FPlayerHealth Same;
	Same.Reset(Params);
	Same.TakeBlow(Blow(1.0, FVector2D::ZeroVector), Context, Params, 1, Events);
	TestEqual(TEXT("Same point: backwards"), Same.GetKnockbackVelocity(Params).X, -700.0, 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHealthHealAndHeartsTest, "CenizaYLuz.Logic.Health.HealAndHearts", CENIZA_LOGIC_TEST_FLAGS)
bool FHealthHealAndHeartsTest::RunTest(const FString& Parameters)
{
	FHealthParams Params = CenizaTest::HealthParams();
	Params.MaxHearts = 5;
	FPlayerHealth Health;
	Health.Reset(Params);
	TArray<FLogicEvent> Events;
	TestEqual(TEXT("Full health heals nothing"), Health.Heal(4, 1, Events), 0);
	TestEqual(TEXT("And reports nothing"), Events.Num(), 0);

	Health.TakeBlow(Blow(6.0), Plain, Params, 2, Events);
	TestEqual(TEXT("Heals what was asked"), Health.Heal(2, 3, Events), 2);
	TestEqual(TEXT("12 now"), Health.GetQuarters(), 12);
	TestEqual(TEXT("Never above the maximum"), Health.Heal(100, 4, Events), 4);
	TestEqual(TEXT("Back to 16"), Health.GetQuarters(), 16);
	TestEqual(TEXT("Heal events"), CenizaTest::CountEventsOf(Events, ELogicEventType::PlayerHealed), 2);
	TestEqual(TEXT("Zero or negative heals nothing"), Health.Heal(-3, 5, Events), 0);

	Advance(Health, 61);
	Health.TakeBlow(Blow(4.0), Plain, Params, 6, Events);
	TestTrue(TEXT("A heart container is added"), Health.AddHeart(Params, 7, Events));
	TestEqual(TEXT("Five hearts"), Health.GetHearts(Params), 5);
	TestEqual(TEXT("The maximum went up by a heart"), Health.GetMaxQuarters(), 20);
	TestEqual(TEXT("The new heart comes full"), Health.GetQuarters(), 16);
	TestEqual(TEXT("It was reported with the hearts now"), Events.Last().Value, 5.0f);
	TestFalse(TEXT("No more than MaxHearts"), Health.AddHeart(Params, 8, Events));
	TestEqual(TEXT("The limit changes nothing"), Health.GetMaxQuarters(), 20);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
