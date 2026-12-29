#include "CenizaGeometry.h"
#include "CenizaMovement.h"
#include "CenizaTacticsTestSupport.h"
#include "CenizaTestFlags.h"
#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using CenizaTest::FEnemyRun;

/* The tricks of each behaviour: the Brute's front and wave, the Circler's flank, the Shooter's leap and the wounded leash. */

namespace
{
	/** A brute at the origin facing +X, already chasing a player at PlayerPos. */
	FEnemyRun Brute(const FVector2D& PlayerPos)
	{
		FEnemyRun Run(CenizaTest::BruteParams(), FVector2D::ZeroVector, PlayerPos, false, 1, CenizaTest::TacticalRules());
		Run.FinishSpawn();
		return Run;
	}

	FEnemyRun Shooter(const FVector2D& PlayerPos, const CenizaTest::FTestGround* Ground)
	{
		FEnemyRun Run(CenizaTest::ShooterParams(), FVector2D::ZeroVector, PlayerPos, false, 1, CenizaTest::TacticalRules());
		Run.FinishSpawn();
		Run.Context.Ground = Ground;
		return Run;
	}
} // namespace

CENIZA_WORLD_TEST(FBruteFrontTest, "CenizaYLuz.Logic.Tactics.Brute.TheFrontTakesFortyPercentOfThePulse")
{
	FEnemyRun Run = Brute(FVector2D(400.0, 0.0));
	const double Dealt = Run.Enemy.ReceivePulse(-1, 10.0, FVector2D(150.0, 0.0), Run.Rng, 5, Run.Events);
	TestEqual(TEXT("Four of ten"), Dealt, 4.0, 1e-9);
	TestEqual(TEXT("Taken from its life"), Run.Enemy.GetHealth(), 106.0, 1e-9);
	TestEqual(TEXT("Reported for the spark"), Run.CountEvents(ELogicEventType::PulseResisted), 1);
	const FLogicEvent* Spark = Run.Events.FindByPredicate([](const FLogicEvent& E) { return E.Type == ELogicEventType::PulseResisted; });
	TestTrue(TEXT("With who and how much"), Spark && Spark->TargetId == 1 && Spark->Value == 4.0f && Spark->Step == 5);
	TestEqual(
		TEXT("The same shot does nothing twice"), Run.Enemy.ReceivePulse(-1, 10.0, FVector2D(150.0, 0.0), Run.Rng, 6, Run.Events), 0.0);
	TestEqual(TEXT("Nor another spark"), Run.CountEvents(ELogicEventType::PulseResisted), 1);
	// Just inside the edge of the front.
	const FVector2D Edge = FVector2D(FMath::Cos(1.2), FMath::Sin(1.2)) * 150.0;
	TestEqual(TEXT("Still front at 69 degrees"), Run.Enemy.ReceivePulse(-2, 10.0, Edge, Run.Rng, 7, Run.Events), 4.0, 1e-9);
	return true;
}

CENIZA_WORLD_TEST(FBruteFlankTakesAllTest, "CenizaYLuz.Logic.Tactics.Brute.FromTheSideOrBackThePulseIsWhole")
{
	FEnemyRun Run = Brute(FVector2D(400.0, 0.0));
	const FVector2D Side = FVector2D(FMath::Cos(1.3), FMath::Sin(1.3)) * 150.0;
	TestEqual(TEXT("Side"), Run.Enemy.ReceivePulse(-1, 10.0, Side, Run.Rng, 0, Run.Events), 10.0, 1e-9);
	TestEqual(TEXT("Back"), Run.Enemy.ReceivePulse(-2, 10.0, FVector2D(-150.0, 0.0), Run.Rng, 0, Run.Events), 10.0, 1e-9);
	TestEqual(TEXT("The blade is not a Pulse"), Run.Enemy.ReceiveHit(1, 10.0, FVector2D(150.0, 0.0), Run.Rng, 0, Run.Events), 10.0, 1e-9);
	TestEqual(TEXT("No spark"), Run.CountEvents(ELogicEventType::PulseResisted), 0);

	FEnemyRun Small(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(400.0, 0.0), false, 1, CenizaTest::TacticalRules());
	Small.FinishSpawn();
	TestEqual(TEXT("Only the heavy front resists"), Small.Enemy.ReceivePulse(-1, 10.0, FVector2D(150.0, 0.0), Small.Rng, 0, Small.Events),
		10.0, 1e-9);
	return true;
}

CENIZA_WORLD_TEST(FBruteWaveTest, "CenizaYLuz.Logic.Tactics.Brute.WaveAfterItsWarning")
{
	FEnemyRun Run = Brute(FVector2D(900.0, 0.0));
	Run.Tick();
	TestTrue(TEXT("It warns"), Run.Enemy.GetPhase() == EEnemyPhase::Windup && Run.Enemy.IsWaveAttack());
	const FLogicEvent* Warning =
		Run.Events.FindByPredicate([](const FLogicEvent& E) { return E.Type == ELogicEventType::EnemyWindupStarted; });
	TestTrue(TEXT("The warning says it is a wave"), Warning && Warning->Value == 1.0f);
	TestTrue(TEXT("Its way is marked at once"), Run.Enemy.GetWaveDirection().Equals(FVector2D(1.0, 0.0), 1e-9));
	// The player steps aside: the wave does not follow.
	Run.Context.PlayerPos = FVector2D(900.0, 400.0);
	int32 Steps = 0;
	while (!Run.Out.bStartWave && Steps < 200)
	{
		Run.Tick();
		++Steps;
	}
	TestEqual(TEXT("After 1.05 s of warning"), Steps, CenizaTest::StepsFor(1.05));
	TestTrue(TEXT("Along the marked way"), Run.Out.Wave.Direction.Equals(FVector2D(1.0, 0.0), 1e-9));
	TestEqual(TEXT("Its speed"), Run.Out.Wave.Speed, 800.0);
	TestEqual(TEXT("Its range"), Run.Out.Wave.Range, 1400.0);
	TestEqual(TEXT("Its damage"), Run.Out.Wave.Damage, 4.0);
	TestTrue(TEXT("It can be dodged perfectly"), Run.Out.Wave.Attack != 0 && Run.Out.Wave.Attack == Run.Enemy.GetAttackKey());
	TestFalse(TEXT("The slam of this attack hurts nobody"), Run.Out.bStrike);
	Run.TickWhile(EEnemyPhase::Active);
	TestEqual(TEXT("It recovers"), Run.TickWhile(EEnemyPhase::Recover), CenizaTest::StepsFor(1.4));
	return true;
}

CENIZA_WORLD_TEST(FBruteWaveCooldownTest, "CenizaYLuz.Logic.Tactics.Brute.WaveWaitsItsCooldown")
{
	FEnemyRun Run = Brute(FVector2D(1300.0, 0.0));
	int32 Launches[2] = {0, 0};
	int32 Found = 0;
	for (int32 Step = 1; Step <= 1200 && Found < 2; ++Step)
	{
		// The player keeps their distance.
		Run.Context.PlayerPos = Run.Position + FVector2D(900.0, 0.0);
		Run.Tick();
		if (Run.Out.bStartWave)
		{
			Launches[Found++] = Step;
		}
	}
	if (!TestEqual(TEXT("Two waves"), Found, 2))
	{
		return false;
	}
	const int32 Between = Launches[1] - Launches[0];
	TestTrue(TEXT("Cooldown of 4.5 s and the new warning"), Between >= CenizaTest::StepsFor(4.5) + CenizaTest::StepsFor(1.05) - 2 &&
																Between <= CenizaTest::StepsFor(4.5) + CenizaTest::StepsFor(1.05) + 2);
	return true;
}

CENIZA_WORLD_TEST(FBruteNoWaveTest, "CenizaYLuz.Logic.Tactics.Brute.NoWaveCloseOrTooFarOrWithoutATurn")
{
	FEnemyRun Near = Brute(FVector2D(540.0, 0.0));
	Near.Tick();
	TestTrue(TEXT("At 5.4 m it walks"), Near.Enemy.GetPhase() == EEnemyPhase::Chase && Near.Enemy.GetVelocity().X > 0.0);
	FEnemyRun Far = Brute(FVector2D(1500.0, 0.0));
	Far.Tick();
	TestTrue(TEXT("Beyond its range it walks"), Far.Enemy.GetPhase() == EEnemyPhase::Chase);
	FEnemyRun Held = Brute(FVector2D(900.0, 0.0));
	Held.Enemy.SetAttackTurn(false);
	Held.Tick(30);
	TestTrue(TEXT("Without a turn it only walks"), Held.Enemy.GetPhase() == EEnemyPhase::Chase && Held.Position.X > 0.0);
	TestTrue(TEXT("And it asks for one"), Held.Enemy.WantsAttackTurn(Held.Context));
	return true;
}

CENIZA_WORLD_TEST(FBruteWaveCounterTest, "CenizaYLuz.Logic.Tactics.Brute.ACounterCutsTheWave")
{
	FEnemyRun Run = Brute(FVector2D(900.0, 0.0));
	Run.Tick(10);
	Run.Enemy.ReceiveHit(1, 5.0, FVector2D(100.0, 0.0), Run.Rng, 0, Run.Events, true);
	int32 Sent = 0;
	for (int32 Step = 0; Step < 120; ++Step)
	{
		Run.Tick();
		Sent += Run.Out.bStartWave ? 1 : 0;
	}
	TestEqual(TEXT("No wave leaves, not even after the stagger (cooldown)"), Sent, 0);
	TestFalse(TEXT("Not a wave attack any more"), Run.Enemy.IsWaveAttack());
	return true;
}

namespace
{
	/** Degrees between where the player looks (+X from the origin) and the enemy. */
	double OffTheLook(const FVector2D& Position)
	{
		return FMath::RadiansToDegrees(FMath::Abs(FMath::Atan2(Position.Y, Position.X)));
	}

	FEnemyRun Circler(uint64 Seed)
	{
		FEnemyRun Run(CenizaTest::CirclerParams(), FVector2D(480.0, 20.0), FVector2D::ZeroVector, false, Seed, CenizaTest::TacticalRules());
		Run.Context.bHasPlayerYaw = true;
		Run.FinishSpawn();
		return Run;
	}
} // namespace

CENIZA_WORLD_TEST(FCirclerFlanksTest, "CenizaYLuz.Logic.Tactics.Circler.GoesToTheSideAndKeepsMoving")
{
	for (uint64 Seed = 1; Seed <= 4; ++Seed)
	{
		FEnemyRun Run = Circler(Seed);
		Run.Enemy.SetAttackTurn(false);
		Run.Tick(120);
		double Least = 180.0;
		double Most = 0.0;
		double Walked = 0.0;
		for (int32 Step = 0; Step < 240; ++Step)
		{
			const FVector2D Before = Run.Position;
			Run.Tick();
			Walked += FVector2D::Distance(Before, Run.Position);
			Least = FMath::Min(Least, OffTheLook(Run.Position));
			Most = FMath::Max(Most, OffTheLook(Run.Position));
		}
		TestTrue(
			FString::Printf(TEXT("Seed %llu stays on the side (%.0f to %.0f degrees)"), Seed, Least, Most), Least > 66.0 && Most < 114.0);
		TestTrue(TEXT("From one end of the sector to the other"), Least < 76.0 && Most > 104.0);
		TestTrue(TEXT("Never standing"), Walked > 800.0);
		TestTrue(TEXT("And never attacking without a turn"), Run.CountEvents(ELogicEventType::EnemyWindupStarted) == 0);
	}
	return true;
}

CENIZA_WORLD_TEST(FCirclerFollowsTheLookTest, "CenizaYLuz.Logic.Tactics.Circler.FollowsWhereThePlayerLooks")
{
	FEnemyRun Run = Circler(3);
	Run.Enemy.SetAttackTurn(false);
	Run.Tick(180);
	Run.Context.PlayerYaw = UE_DOUBLE_PI;
	Run.Tick(240);
	const double Off = FMath::Abs(WrapAngle(FMath::Atan2(Run.Position.Y, Run.Position.X) - Run.Context.PlayerYaw));
	TestTrue(TEXT("On the side of the new look"), Off > 1.15 && Off < 2.0);
	return true;
}

CENIZA_WORLD_TEST(FCirclerDashesFromTheSideTest, "CenizaYLuz.Logic.Tactics.Circler.WithATurnItDashesFromTheFlank")
{
	FEnemyRun Run = Circler(2);
	TestTrue(TEXT("It gets to attack"), Run.TickUntil(EEnemyPhase::Windup, 600) > 0);
	TestTrue(TEXT("From off the front"), OffTheLook(Run.Position) > 45.0);
	return true;
}

CENIZA_WORLD_TEST(FCirclerNoFacingTest, "CenizaYLuz.Logic.Tactics.Circler.WithoutAFacingItCirclesAsBefore")
{
	FEnemyRun Run = Circler(2);
	Run.Context.bHasPlayerYaw = false;
	Run.Enemy.SetAttackTurn(false);
	double Swept = 0.0;
	Run.Tick(30);
	for (int32 Step = 0; Step < 300; ++Step)
	{
		const FVector2D Before = Run.Position;
		Run.Tick();
		Swept += FMath::Atan2(FVector2D::CrossProduct(Before, Run.Position), FVector2D::DotProduct(Before, Run.Position));
	}
	// Five seconds at about a radian a second.
	TestTrue(TEXT("Round and round one way"), FMath::Abs(Swept) > 4.0);
	return true;
}

CENIZA_WORLD_TEST(FShooterHopTest, "CenizaYLuz.Logic.Tactics.Shooter.LeapsThreeMetresBack")
{
	const CenizaTest::FTestGround Ground;
	FEnemyRun Run = Shooter(FVector2D(300.0, 0.0), &Ground);
	Run.Tick();
	TestTrue(TEXT("It leaps"), Run.Enemy.IsHopping() && Run.Enemy.IsMovementCommitted());
	TestEqual(TEXT("Reported"), Run.CountEvents(ELogicEventType::EnemyHopStarted), 1);
	Run.Tick(CenizaTest::StepsFor(0.3) - 1);
	TestEqual(TEXT("Three metres straight back"), Run.Position.X, -300.0, 1e-6);
	TestFalse(TEXT("Landed"), Run.Enemy.IsHopping());
	Run.Tick();
	TestTrue(TEXT("Then it takes aim as always"), Run.TickUntil(EEnemyPhase::Windup, 120) >= CenizaTest::StepsFor(0.4) - 2);
	return true;
}

CENIZA_WORLD_TEST(FShooterNoGroundTest, "CenizaYLuz.Logic.Tactics.Shooter.NoLeapWithoutFloor")
{
	CenizaTest::FTestGround NoFloor;
	NoFloor.bClear = false;
	const CenizaTest::FTestGround* Cases[] = {&NoFloor, nullptr};
	for (const CenizaTest::FTestGround* Ground : Cases)
	{
		FEnemyRun Run = Shooter(FVector2D(300.0, 0.0), Ground);
		Run.Tick(60);
		TestEqual(TEXT("No leap"), Run.CountEvents(ELogicEventType::EnemyHopStarted), 0);
		TestEqual(TEXT("It walks away at its pace"), Run.Position.X, -260.0, 6.0);
	}
	return true;
}

CENIZA_WORLD_TEST(FShooterCrackTest, "CenizaYLuz.Logic.Tactics.Shooter.NoLeapOverACrack")
{
	const CenizaTest::FTestGround Ground;
	const TArray<FBox2D> Across = {FBox2D(FVector2D(-180.0, -200.0), FVector2D(-120.0, 200.0))};
	FEnemyRun Run = Shooter(FVector2D(300.0, 0.0), &Ground);
	Run.Context.Cracks = Across;
	Run.Tick();
	TestEqual(TEXT("A crack on the way: no leap"), Run.CountEvents(ELogicEventType::EnemyHopStarted), 0);
	const TArray<FBox2D> Beside = {FBox2D(FVector2D(-180.0, 200.0), FVector2D(-120.0, 400.0))};
	FEnemyRun Free = Shooter(FVector2D(300.0, 0.0), &Ground);
	Free.Context.Cracks = Beside;
	Free.Tick();
	TestEqual(TEXT("A crack to the side does not matter"), Free.CountEvents(ELogicEventType::EnemyHopStarted), 1);
	return true;
}

CENIZA_WORLD_TEST(FShooterHopCooldownTest, "CenizaYLuz.Logic.Tactics.Shooter.LeapsEveryFourSecondsAtMost")
{
	const CenizaTest::FTestGround Ground;
	FEnemyRun Run = Shooter(FVector2D(300.0, 0.0), &Ground);
	int32 Leaps[2] = {0, 0};
	int32 Found = 0;
	for (int32 Step = 1; Step <= 600 && Found < 2; ++Step)
	{
		// The player stays on top of it.
		Run.Context.PlayerPos = Run.Position + FVector2D(300.0, 0.0);
		const int32 Before = Run.CountEvents(ELogicEventType::EnemyHopStarted);
		Run.Tick();
		if (Run.CountEvents(ELogicEventType::EnemyHopStarted) > Before)
		{
			Leaps[Found++] = Step;
		}
	}
	TestEqual(TEXT("Two leaps"), Found, 2);
	TestTrue(TEXT("Four seconds apart"), FMath::Abs(Leaps[1] - Leaps[0] - CenizaTest::StepsFor(4.0)) <= 1);
	return true;
}

CENIZA_WORLD_TEST(FShooterHopStaggerTest, "CenizaYLuz.Logic.Tactics.Shooter.ABlowCutsTheLeap")
{
	const CenizaTest::FTestGround Ground;
	FEnemyRun Run = Shooter(FVector2D(300.0, 0.0), &Ground);
	Run.Tick(3);
	Run.Enemy.ReceiveHit(1, 5.0, FVector2D(100.0, 0.0), Run.Rng, 0, Run.Events);
	TestTrue(TEXT("Staggered, not leaping"), Run.Enemy.GetPhase() == EEnemyPhase::Stagger && !Run.Enemy.IsHopping());
	Run.Tick(60);
	TestEqual(TEXT("And it does not carry on"), Run.CountEvents(ELogicEventType::EnemyHopStarted), 1);
	return true;
}

CENIZA_WORLD_TEST(FWoundedLeashTest, "CenizaYLuz.Logic.Tactics.Leash.TheWoundedAnswerFromAsFarAsThePulseReaches")
{
	// Loses an unhurt player beyond 1200 * 1.6 = 1920; the Pulse reaches its body from 2032 + 95.
	const auto Make = [](double Distance)
	{
		FEnemyRun Run(CenizaTest::BruteParams(), FVector2D::ZeroVector, FVector2D(Distance, 0.0), true, 1, CenizaTest::TacticalRules());
		Run.Context.PlayerReach = 2032.0;
		return Run;
	};
	FEnemyRun Shot = Make(2100.0);
	Shot.Enemy.ReceivePulse(-1, 10.0, FVector2D(100.0, 0.0), Shot.Rng, 0, Shot.Events);
	Shot.Tick(60);
	TestTrue(TEXT("Shot from beyond its interest, it comes"), Shot.Enemy.IsAlerted() && Shot.Position.X > 50.0);

	FEnemyRun Whole = Make(500.0);
	Whole.Tick(5);
	Whole.Context.PlayerPos = FVector2D(3000.0, 0.0);
	Whole.Tick(5);
	TestFalse(TEXT("Unhurt, it lets go as always"), Whole.Enemy.IsAlerted());

	FEnemyRun Left = Make(2100.0);
	Left.Enemy.ReceivePulse(-1, 10.0, FVector2D(100.0, 0.0), Left.Rng, 0, Left.Events);
	Left.Tick(5);
	Left.Context.PlayerPos = FVector2D(3000.0, 0.0);
	Left.Tick(5);
	TestFalse(TEXT("Wounded, it lets go of one out of reach of any shot"), Left.Enemy.IsAlerted());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
