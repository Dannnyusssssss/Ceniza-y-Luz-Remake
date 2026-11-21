#include "CenizaCombatTestSupport.h"
#include "CenizaCombo.h"
#include "CenizaPlayerStrike.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	/** An enemy that can be hit at once (a roaming one starts Idle, not Spawning). */
	void AddEnemy(TArray<FEnemy>& Enemies, int32 Id, const FEnemyParams& Params, const FVector2D& Position)
	{
		FEnemy Enemy;
		Enemy.Spawn(Id, Params, CenizaTest::EnemyRules(), Position, 0.0, true);
		Enemies.Add(Enemy);
	}

	FStrikeSpec FirstSwing(int32 SwingId)
	{
		return MakeStrikeSpec(CenizaTest::ComboParams().Steps[0], FVector2D::ZeroVector, 0.0, SwingId);
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrikeSpecTest, "CenizaYLuz.Logic.Strike.SpecFromCombo", CENIZA_LOGIC_TEST_FLAGS)
bool FStrikeSpecTest::RunTest(const FString& Parameters)
{
	const FComboParams Combo = CenizaTest::ComboParams();
	const FStrikeSpec Third = MakeStrikeSpec(Combo.Steps[2], FVector2D(10.0, -20.0), 1.5, 7);
	TestEqual(TEXT("Damage of the third swing"), Third.Damage, 20.0);
	TestEqual(TEXT("Its reach"), Third.Range, 230.0);
	TestEqual(TEXT("Its arc"), Third.HalfArc, 1.4);
	TestEqual(TEXT("The swing id"), Third.SwingId, 7);
	TestEqual(TEXT("The facing"), Third.FacingYaw, 1.5);
	TestEqual(TEXT("The attacker"), Third.AttackerPos.Y, -20.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrikeMultipleTest, "CenizaYLuz.Logic.Strike.HitsSeveralEnemies", CENIZA_LOGIC_TEST_FLAGS)
bool FStrikeMultipleTest::RunTest(const FString& Parameters)
{
	TArray<FEnemy> Enemies;
	AddEnemy(Enemies, 1, CenizaTest::ChargerParams(), FVector2D(150.0, 0.0));
	AddEnemy(Enemies, 2, CenizaTest::ChargerParams(), FVector2D(120.0, 100.0));
	AddEnemy(Enemies, 3, CenizaTest::ChargerParams(), FVector2D(-150.0, 0.0));
	AddEnemy(Enemies, 4, CenizaTest::ChargerParams(), FVector2D(400.0, 0.0));
	// 235 cm away (190 + 45 of its radius): still reached at the very edge.
	AddEnemy(Enemies, 5, CenizaTest::ChargerParams(), FVector2D(230.0, 0.0));
	// One that is still appearing cannot be hit.
	FEnemy Appearing;
	Appearing.Spawn(6, CenizaTest::ChargerParams(), CenizaTest::EnemyRules(), FVector2D(150.0, 50.0), 0.0, false);
	Enemies.Add(Appearing);

	FRng Rng;
	TArray<FLogicEvent> Events;
	const int32 Hurt = ApplyStrike(FirstSwing(1), Enemies, Rng, 10, Events);
	TestEqual(TEXT("Three enemies in the cone and within reach are hurt"), Hurt, 3);
	TestEqual(TEXT("In front: 20 - 10"), Enemies[0].GetHealth(), 10.0);
	TestEqual(TEXT("In the cone, to the side"), Enemies[1].GetHealth(), 10.0);
	TestEqual(TEXT("Behind: untouched"), Enemies[2].GetHealth(), 20.0);
	TestEqual(TEXT("Too far: untouched"), Enemies[3].GetHealth(), 20.0);
	TestEqual(TEXT("At the edge of the reach plus its body: hurt"), Enemies[4].GetHealth(), 10.0);
	TestEqual(TEXT("Still appearing: untouched"), Enemies[5].GetHealth(), 20.0);
	TestEqual(TEXT("One hit event per enemy hurt"), CenizaTest::CountEventsOf(Events, ELogicEventType::HitLanded), 3);
	TestTrue(TEXT("Each one pushed away from the attacker"), Enemies[0].GetVelocity().X > 0.0);

	// The facing matters.
	TArray<FEnemy> Others;
	AddEnemy(Others, 1, CenizaTest::ChargerParams(), FVector2D(0.0, 150.0));
	FStrikeSpec Sideways = FirstSwing(1);
	TestEqual(TEXT("Facing +X the enemy at +Y is outside the cone"), ApplyStrike(Sideways, Others, Rng, 1, Events), 0);
	Sideways.FacingYaw = UE_DOUBLE_HALF_PI;
	TestEqual(TEXT("Facing +Y it is hit"), ApplyStrike(Sideways, Others, Rng, 2, Events), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrikeOncePerSwingTest, "CenizaYLuz.Logic.Strike.OncePerSwing", CENIZA_LOGIC_TEST_FLAGS)
bool FStrikeOncePerSwingTest::RunTest(const FString& Parameters)
{
	TArray<FEnemy> Enemies;
	AddEnemy(Enemies, 1, CenizaTest::BruteParams(), FVector2D(150.0, 0.0));
	AddEnemy(Enemies, 2, CenizaTest::BruteParams(), FVector2D(150.0, 40.0));
	FRng Rng;
	TArray<FLogicEvent> Events;
	TestEqual(TEXT("Both hurt by swing 1"), ApplyStrike(FirstSwing(1), Enemies, Rng, 1, Events), 2);
	// The blade stays open for several steps: asking again with the same swing does nothing.
	for (int32 Step = 2; Step < 8; ++Step)
	{
		TestEqual(TEXT("The same swing does not hurt again"), ApplyStrike(FirstSwing(1), Enemies, Rng, Step, Events), 0);
	}
	TestEqual(TEXT("Health 100 after one blow"), Enemies[0].GetHealth(), 100.0);
	TestEqual(TEXT("Only two hit events"), CenizaTest::CountEventsOf(Events, ELogicEventType::HitLanded), 2);
	TestEqual(TEXT("The next swing hurts both"), ApplyStrike(FirstSwing(2), Enemies, Rng, 20, Events), 2);
	TestEqual(TEXT("Health 90"), Enemies[1].GetHealth(), 90.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrikeComboTest, "CenizaYLuz.Logic.Strike.WithTheCombo", CENIZA_LOGIC_TEST_FLAGS)
bool FStrikeComboTest::RunTest(const FString& Parameters)
{
	const FComboParams Params = CenizaTest::ComboParams();
	TArray<FEnemy> Enemies;
	AddEnemy(Enemies, 1, CenizaTest::BruteParams(), FVector2D(150.0, 0.0));
	FCombo Combo;
	FRng Rng;
	TArray<FLogicEvent> Events;
	int32 HitSteps = 0;
	for (int32 Step = 1; Step <= 90; ++Step)
	{
		Combo.Press();
		Combo.Advance(FixedStepSeconds, Params, true, Step, Events);
		if (Combo.IsHitWindowOpen())
		{
			++HitSteps;
			ApplyStrike(
				MakeStrikeSpec(Combo.GetStepParams(Params), FVector2D::ZeroVector, 0.0, Combo.GetSwingId()), Enemies, Rng, Step, Events);
		}
	}
	TestTrue(TEXT("The blade was open for several steps in each swing"), HitSteps > 12);
	TestEqual(TEXT("Yet each of the three swings hurt once"), CenizaTest::CountEventsOf(Events, ELogicEventType::HitLanded), 3);
	TestEqual(TEXT("Damage of the combo: 10 + 12 + 20"), Enemies[0].GetHealth(), 110.0 - 42.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrikeDefeatTest, "CenizaYLuz.Logic.Strike.DefeatsAndDropsSparks", CENIZA_LOGIC_TEST_FLAGS)
bool FStrikeDefeatTest::RunTest(const FString& Parameters)
{
	TArray<FEnemy> Enemies;
	AddEnemy(Enemies, 1, CenizaTest::ChargerParams(), FVector2D(150.0, 0.0));
	AddEnemy(Enemies, 2, CenizaTest::ChargerParams(), FVector2D(150.0, 30.0));
	FRng Rng(11);
	TArray<FLogicEvent> Events;
	const FStrikeSpec Third = MakeStrikeSpec(CenizaTest::ComboParams().Steps[2], FVector2D::ZeroVector, 0.0, 3);
	TestEqual(TEXT("The third swing (20) kills both Brumillas (20 health)"), ApplyStrike(Third, Enemies, Rng, 5, Events), 2);
	TestEqual(TEXT("Two defeats"), CenizaTest::CountEventsOf(Events, ELogicEventType::EntityDefeated), 2);
	TestEqual(TEXT("Two sparks events"), CenizaTest::CountEventsOf(Events, ELogicEventType::SparksDropped), 2);
	for (const FLogicEvent& Event : Events)
	{
		if (Event.Type == ELogicEventType::SparksDropped)
		{
			TestTrue(TEXT("Between 2 and 3 sparks each"), Event.Value >= 2.0f && Event.Value <= 3.0f);
		}
	}
	TestEqual(TEXT("They are fading, not dead"), Enemies[0].GetPhase(), EEnemyPhase::Dying);
	TestEqual(TEXT("A fading enemy takes no more blows"),
		ApplyStrike(MakeStrikeSpec(CenizaTest::ComboParams().Steps[2], FVector2D::ZeroVector, 0.0, 4), Enemies, Rng, 6, Events), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrikePointersTest, "CenizaYLuz.Logic.Strike.EnemiesApart", CENIZA_LOGIC_TEST_FLAGS)
bool FStrikePointersTest::RunTest(const FString& Parameters)
{
	// Enemies that live in separate objects (one actor each) are offered as a list of pointers: the same result as the array.
	TArray<FEnemy> Array;
	AddEnemy(Array, 1, CenizaTest::ChargerParams(), FVector2D(150.0, 0.0));
	AddEnemy(Array, 2, CenizaTest::ChargerParams(), FVector2D(-150.0, 0.0));
	AddEnemy(Array, 3, CenizaTest::ChargerParams(), FVector2D(120.0, 100.0));

	TArray<FEnemy*> Pointers;
	Pointers.Add(&Array[0]);
	Pointers.Add(nullptr);
	Pointers.Add(&Array[1]);
	Pointers.Add(&Array[2]);

	FRng Rng;
	TArray<FLogicEvent> Events;
	TestEqual(TEXT("Two hurt, the null entry skipped"), ApplyStrike(FirstSwing(1), Pointers, Rng, 10, Events), 2);
	TestEqual(TEXT("In front"), Array[0].GetHealth(), 10.0);
	TestEqual(TEXT("Behind"), Array[1].GetHealth(), 20.0);
	TestEqual(TEXT("In the cone"), Array[2].GetHealth(), 10.0);
	TestEqual(TEXT("Once per swing through the list too"), ApplyStrike(FirstSwing(1), Pointers, Rng, 11, Events), 0);
	TestEqual(TEXT("A new swing hits again"), ApplyStrike(FirstSwing(2), Pointers, Rng, 12, Events), 2);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
