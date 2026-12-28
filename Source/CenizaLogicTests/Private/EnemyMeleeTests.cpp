#include "CenizaCombatTestSupport.h"
#include "CenizaEnemy.h"
#include "CenizaTestFlags.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using CenizaTest::FEnemyRun;
using CenizaTest::StepsFor;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChargerCycleTest, "CenizaYLuz.Logic.Enemy.Charger.Cycle", CENIZA_LOGIC_TEST_FLAGS)
bool FChargerCycleTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(160.0, 0.0));
	Run.FinishSpawn();
	TestEqual(TEXT("Chasing"), Run.Enemy.GetPhase(), EEnemyPhase::Chase);
	TestEqual(TEXT("The player is already in range: the warning starts on the first step"), Run.TickUntil(EEnemyPhase::Windup), 1);
	Run.Tick();
	TestEqual(TEXT("Warning"), Run.Enemy.GetPhase(), EEnemyPhase::Windup);
	TestEqual(TEXT("It reported the warning"), Run.CountEvents(ELogicEventType::EnemyWindupStarted), 1);
	TestEqual(TEXT("It stands still while warning"), Run.Enemy.GetVelocity().Size(), 0.0);

	// The warning lasts 0.55 s (it already ran one step above).
	const int32 Windup = 1 + Run.TickWhile(EEnemyPhase::Windup);
	TestEqual(TEXT("Warning lasts 0.55 s"), Windup, StepsFor(0.55));
	TestEqual(TEXT("Attack"), Run.Enemy.GetPhase(), EEnemyPhase::Active);
	TestEqual(TEXT("It reported the attack"), Run.CountEvents(ELogicEventType::EnemyAttackStarted), 1);
	TestEqual(TEXT("It faces the player after fixing the lunge"), Run.Enemy.GetYaw(), 0.0, 1e-9);

	Run.Tick();
	TestEqual(TEXT("It lunges at LungeSpeed toward the player"), Run.Enemy.GetVelocity().X, 600.0, 1e-6);
	TestTrue(TEXT("The lunge is a committed straight line"), Run.Enemy.IsMovementCommitted());
	const int32 Active = 1 + Run.TickWhile(EEnemyPhase::Active);
	TestEqual(TEXT("The attack lasts 0.3 s"), Active, StepsFor(0.3));
	TestTrue(TEXT("The lunge reached the player and asked for a strike"), Run.Strikes > 0);

	TestEqual(TEXT("Pause to counterattack"), Run.Enemy.GetPhase(), EEnemyPhase::Recover);
	Run.Tick();
	TestEqual(TEXT("It does not move while recovering"), Run.Enemy.GetMoveVelocity().Size(), 0.0);
	const int32 Recover = 1 + Run.TickWhile(EEnemyPhase::Recover);
	TestEqual(TEXT("The pause lasts 0.8 s"), Recover, StepsFor(0.8));
	TestEqual(TEXT("Then it goes back to chasing"), Run.Enemy.GetPhase(), EEnemyPhase::Chase);

	// And the cycle starts again.
	Run.TickUntil(EEnemyPhase::Windup);
	TestEqual(TEXT("A second warning"), Run.CountEvents(ELogicEventType::EnemyWindupStarted), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChargerStrikeTest, "CenizaYLuz.Logic.Enemy.Charger.StrikeOnce", CENIZA_LOGIC_TEST_FLAGS)
bool FChargerStrikeTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(160.0, 0.0));
	Run.FinishSpawn();
	Run.TickUntil(EEnemyPhase::Active);
	FVector2D BeforeTick = Run.Position;
	int32 Guard = 0;
	while (!Run.Out.bStrike && Run.Enemy.GetPhase() == EEnemyPhase::Active && Guard++ < 100)
	{
		BeforeTick = Run.Position;
		Run.Tick();
	}
	TestTrue(TEXT("The lunge asks for a strike"), Run.Out.bStrike);
	TestEqual(TEXT("With the enemy's damage"), Run.Out.Strike.Damage, 2.0);
	TestTrue(TEXT("From where the enemy was when it struck"), Run.Out.Strike.From.Equals(BeforeTick, 1e-6));

	// The game layer says it landed: this attack does not hurt again.
	Run.Enemy.MarkStrikeLanded();
	const int32 Before = Run.Strikes;
	Run.TickWhile(EEnemyPhase::Active);
	TestEqual(TEXT("No second strike in the same attack"), Run.Strikes, Before);

	// A player far from the lunge is not touched.
	FEnemyRun Far(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(160.0, 0.0));
	Far.FinishSpawn();
	Far.TickUntil(EEnemyPhase::Windup);
	Far.Context.PlayerPos = FVector2D(0.0, 160.0);
	Far.TickUntil(EEnemyPhase::Active);
	Far.Context.PlayerPos = FVector2D(0.0, 900.0);
	Far.TickWhile(EEnemyPhase::Active);
	TestEqual(TEXT("The lunge goes where the player was; nothing there"), Far.Strikes, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChargerApproachTest, "CenizaYLuz.Logic.Enemy.Charger.Approach", CENIZA_LOGIC_TEST_FLAGS)
bool FChargerApproachTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(1000.0, 0.0));
	Run.FinishSpawn();
	const int32 Steps = Run.TickUntil(EEnemyPhase::Windup, 3000);
	TestTrue(TEXT("It got there"), Steps > 0);
	// 830 cm at 220 cm/s: about 3.77 s.
	TestTrue(TEXT("In about 3.8 s"), Steps >= 225 && Steps <= 230);
	TestTrue(TEXT("The warning starts inside AttackRange"), Run.DistanceToPlayer() <= 170.0);
	TestTrue(TEXT("And not far inside it"), Run.DistanceToPlayer() > 170.0 - 220.0 * FixedStepSeconds - 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBruteSlamTest, "CenizaYLuz.Logic.Enemy.Brute.SlamAtMarkedPoint", CENIZA_LOGIC_TEST_FLAGS)
bool FBruteSlamTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run(CenizaTest::BruteParams(), FVector2D::ZeroVector, FVector2D(200.0, 0.0));
	Run.FinishSpawn();
	Run.Tick();
	TestEqual(TEXT("Warning"), Run.Enemy.GetPhase(), EEnemyPhase::Windup);
	TestEqual(TEXT("The slam is marked SlamReach ahead of the Brute, X"), Run.Enemy.GetSlamPoint().X, 170.0, 1e-6);
	TestEqual(TEXT("Y"), Run.Enemy.GetSlamPoint().Y, 0.0, 1e-6);

	// The player rolls away during the warning; the Brute does not turn nor re-aim.
	Run.Context.PlayerPos = FVector2D(0.0, 900.0);
	const int32 Windup = Run.TickWhile(EEnemyPhase::Windup);
	TestEqual(TEXT("Warning lasts 1.05 s"), Windup, StepsFor(1.05));
	TestEqual(TEXT("It did not turn toward the player"), Run.Enemy.GetYaw(), 0.0, 1e-9);
	TestEqual(TEXT("The slam point did not move"), Run.Enemy.GetSlamPoint().X, 170.0, 1e-6);
	TestEqual(TEXT("It does not move during the warning"), Run.Enemy.GetVelocity().Size(), 0.0);
	const int32 Active = Run.TickWhile(EEnemyPhase::Active);
	TestEqual(TEXT("The slam lasts 0.18 s"), Active, StepsFor(0.18));
	TestEqual(TEXT("The slam hit the empty ground"), Run.Strikes, 0);
	const int32 Recover = Run.TickWhile(EEnemyPhase::Recover);
	TestEqual(TEXT("It recovers for 1.4 s"), Recover, StepsFor(1.4));
	TestEqual(TEXT("And goes back to chasing"), Run.Enemy.GetPhase(), EEnemyPhase::Chase);

	// A player who stays inside the area, even beyond the Brute's body, is hit: the area is around the marked point.
	FEnemyRun Stay(CenizaTest::BruteParams(), FVector2D::ZeroVector, FVector2D(250.0, 0.0));
	Stay.FinishSpawn();
	Stay.TickUntil(EEnemyPhase::Active);
	Stay.Tick();
	TestTrue(TEXT("Standing in the slam area hurts"), Stay.Out.bStrike);
	TestEqual(TEXT("With the Brute's damage"), Stay.Out.Strike.Damage, 6.0);
	Stay.Context.PlayerPos = FVector2D(170.0, 350.0);
	Stay.Strikes = 0;
	Stay.Tick();
	TestEqual(TEXT("Outside the area it does not"), Stay.Strikes, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBruteImpactTest, "CenizaYLuz.Logic.Enemy.Brute.HurtsOnlyOnceTheBlowLands", CENIZA_LOGIC_TEST_FLAGS)
bool FBruteImpactTest::RunTest(const FString& Parameters)
{
	FEnemyParams Params = CenizaTest::BruteParams();
	Params.ImpactDelay = 0.0667;

	FEnemyRun Stay(Params, FVector2D::ZeroVector, FVector2D(200.0, 0.0));
	Stay.FinishSpawn();
	Stay.TickUntil(EEnemyPhase::Active);
	double Before = 0.0;
	while (Stay.Strikes == 0 && Stay.Enemy.GetPhase() == EEnemyPhase::Active)
	{
		Before = Stay.Enemy.GetPhaseTime();
		Stay.Tick();
	}
	TestEqual(TEXT("It lands"), Stay.Strikes, 1);
	TestTrue(TEXT("Not before the fists"), Stay.Enemy.GetPhaseTime() >= Params.ImpactDelay && Before < Params.ImpactDelay);

	// Who gets out before that takes nothing.
	FEnemyRun Leave(Params, FVector2D::ZeroVector, FVector2D(200.0, 0.0));
	Leave.FinishSpawn();
	Leave.TickUntil(EEnemyPhase::Active);
	Leave.Tick(3);
	Leave.Context.PlayerPos = FVector2D(170.0, 400.0);
	Leave.TickWhile(EEnemyPhase::Active);
	TestEqual(TEXT("Out in time"), Leave.Strikes, 0);

	for (const double Good : {0.0, 0.0667})
	{
		Params.ImpactDelay = Good;
		TestTrue(FString::Printf(TEXT("%g is accepted"), Good), IsEnemyParamsValid(Params));
	}
	for (const double Bad : {-0.01, 0.18, 1.0, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()})
	{
		Params.ImpactDelay = Bad;
		TestFalse(FString::Printf(TEXT("%g is refused"), Bad), IsEnemyParamsValid(Params));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBruteNoStaggerTest, "CenizaYLuz.Logic.Enemy.Brute.NotStaggerable", CENIZA_LOGIC_TEST_FLAGS)
bool FBruteNoStaggerTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run(CenizaTest::BruteParams(), FVector2D::ZeroVector, FVector2D(200.0, 0.0));
	Run.FinishSpawn();
	Run.TickUntil(EEnemyPhase::Windup);
	Run.Tick(10);
	FRng Rng;
	const double Dealt = Run.Enemy.ReceiveHit(1, 10.0, FVector2D(-100.0, 0.0), Rng, 1, Run.Events);
	TestEqual(TEXT("It takes the damage"), Dealt, 10.0);
	TestEqual(TEXT("But the warning goes on"), Run.Enemy.GetPhase(), EEnemyPhase::Windup);
	TestEqual(TEXT("No stagger reported"), Run.CountEvents(ELogicEventType::EnemyStaggered), 0);
	TestEqual(TEXT("It is immovable (KnockbackTaken 0)"), Run.Enemy.GetVelocity().Size(), 0.0);

	// Also while chasing.
	FEnemyRun Chasing(CenizaTest::BruteParams(), FVector2D::ZeroVector, FVector2D(1000.0, 0.0));
	Chasing.FinishSpawn();
	Chasing.Tick(5);
	Chasing.Enemy.ReceiveHit(1, 10.0, FVector2D(-100.0, 0.0), Rng, 1, Chasing.Events);
	TestEqual(TEXT("Still chasing"), Chasing.Enemy.GetPhase(), EEnemyPhase::Chase);
	TestEqual(TEXT("Without push"), Chasing.Enemy.GetVelocity().X, 150.0, 1e-6);

	// It can still be defeated.
	Chasing.Enemy.ReceiveHit(2, 500.0, FVector2D(-100.0, 0.0), Rng, 2, Chasing.Events);
	TestEqual(TEXT("Defeated"), Chasing.Enemy.GetPhase(), EEnemyPhase::Dying);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBruteApproachTest, "CenizaYLuz.Logic.Enemy.Brute.Approach", CENIZA_LOGIC_TEST_FLAGS)
bool FBruteApproachTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run(CenizaTest::BruteParams(), FVector2D::ZeroVector, FVector2D(1000.0, 0.0));
	Run.FinishSpawn();
	Run.Tick();
	TestEqual(TEXT("It walks slowly"), Run.Enemy.GetVelocity().X, 150.0, 1e-6);
	const int32 Steps = Run.TickUntil(EEnemyPhase::Windup, 3000);
	TestTrue(TEXT("It gets there"), Steps > 0);
	TestTrue(TEXT("The warning starts inside AttackRange"), Run.DistanceToPlayer() <= 260.0);
	TestTrue(TEXT("And right at its edge"), Run.DistanceToPlayer() > 260.0 - 150.0 * FixedStepSeconds - 1e-6);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
