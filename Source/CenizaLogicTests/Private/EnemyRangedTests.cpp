#include "CenizaCombatTestSupport.h"
#include "CenizaEnemy.h"
#include "CenizaProjectile.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using CenizaTest::FEnemyRun;
using CenizaTest::StepsFor;

namespace
{
	/** A Circler that starts circling at once (the player is inside CircleRadius + margin). Returns it in the Circle phase. */
	FEnemyRun MakeCircling(uint64 Seed)
	{
		FEnemyRun Run(CenizaTest::CirclerParams(), FVector2D::ZeroVector, FVector2D(450.0, 0.0), false, Seed);
		Run.FinishSpawn();
		Run.Tick();
		return Run;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCirclerCycleTest, "CenizaYLuz.Logic.Enemy.Circler.Cycle", CENIZA_LOGIC_TEST_FLAGS)
bool FCirclerCycleTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run = MakeCircling(1);
	TestEqual(TEXT("It starts circling when the player is near"), Run.Enemy.GetPhase(), EEnemyPhase::Circle);
	const double Length = Run.Enemy.GetPhaseLength();
	TestTrue(TEXT("It circles for a time in [1.4, 2.6)"), Length >= 1.4 && Length < 2.6);
	TestTrue(TEXT("In one direction or the other"), Run.Enemy.GetOrbit() == 1 || Run.Enemy.GetOrbit() == -1);

	Run.Tick();
	const FVector2D Walk = Run.Enemy.GetVelocity();
	TestEqual(TEXT("It walks around the player (tangent) at 0.75 of its speed"), FMath::Abs(Walk.Y), 520.0 * 0.75, 1e-6);
	TestEqual(TEXT("In the direction of the orbit"), static_cast<int32>(FMath::Sign(Walk.Y)), Run.Enemy.GetOrbit());
	TestTrue(TEXT("And closing in toward the circling distance"), Walk.X > 0.0);

	double Nearest = 1e9;
	double Farthest = 0.0;
	int32 Steps = 1;
	while (Run.Enemy.GetPhase() == EEnemyPhase::Circle && Steps < 400)
	{
		Nearest = FMath::Min(Nearest, Run.DistanceToPlayer());
		Farthest = FMath::Max(Farthest, Run.DistanceToPlayer());
		Run.Tick();
		++Steps;
	}
	TestEqual(TEXT("It circles exactly the time it chose"), Steps, StepsFor(Length));
	TestTrue(TEXT("Keeping about CircleRadius from the player"), Nearest > 380.0 && Farthest < 460.0);
	TestEqual(TEXT("Then the warning starts"), Run.Enemy.GetPhase(), EEnemyPhase::Windup);

	const int32 Windup = Run.TickWhile(EEnemyPhase::Windup);
	TestEqual(TEXT("Warning lasts 0.42 s"), Windup, StepsFor(0.42));
	TestEqual(TEXT("Dash"), Run.Enemy.GetPhase(), EEnemyPhase::Active);
	Run.Tick();
	TestEqual(TEXT("It dashes at DashSpeed"), Run.Enemy.GetVelocity().Size(), 1200.0, 1e-6);
	TestTrue(TEXT("In a committed straight line"), Run.Enemy.IsMovementCommitted());
	const int32 Active = 1 + Run.TickWhile(EEnemyPhase::Active);
	TestEqual(TEXT("The dash lasts 0.32 s"), Active, StepsFor(0.32));
	TestTrue(TEXT("The dash reached the player"), Run.Strikes > 0);

	TestEqual(TEXT("Pause"), Run.Enemy.GetPhase(), EEnemyPhase::Recover);
	const int32 Recover = Run.TickWhile(EEnemyPhase::Recover);
	TestEqual(TEXT("The pause lasts 0.75 s"), Recover, StepsFor(0.75));
	TestEqual(TEXT("Close to the player it goes back to circling"), Run.Enemy.GetPhase(), EEnemyPhase::Circle);
	TestTrue(TEXT("With a new length in range"), Run.Enemy.GetPhaseLength() >= 1.4 && Run.Enemy.GetPhaseLength() < 2.6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCirclerRangeTest, "CenizaYLuz.Logic.Enemy.Circler.CircleTimeInRange", CENIZA_LOGIC_TEST_FLAGS)
bool FCirclerRangeTest::RunTest(const FString& Parameters)
{
	const double One = MakeCircling(1).Enemy.GetPhaseLength();
	const double Two = MakeCircling(2).Enemy.GetPhaseLength();
	TestTrue(TEXT("Seed 1 in range"), One >= 1.4 && One < 2.6);
	TestTrue(TEXT("Seed 2 in range"), Two >= 1.4 && Two < 2.6);
	TestNotEqual(TEXT("Different seeds give different times"), One, Two);
	TestEqual(TEXT("The same seed gives the same time"), MakeCircling(1).Enemy.GetPhaseLength(), One);

	double Shortest = 1e9;
	double Longest = 0.0;
	int32 Left = 0;
	int32 Right = 0;
	for (uint64 Seed = 1; Seed <= 60; ++Seed)
	{
		const FEnemyRun Run = MakeCircling(Seed);
		const double Length = Run.Enemy.GetPhaseLength();
		TestTrue(TEXT("Every seed inside [min, max]"), Length >= 1.4 && Length <= 2.6);
		Shortest = FMath::Min(Shortest, Length);
		Longest = FMath::Max(Longest, Length);
		(Run.Enemy.GetOrbit() > 0 ? Right : Left)++;
	}
	TestTrue(TEXT("It really varies"), Longest - Shortest > 0.8);
	TestTrue(TEXT("Both directions of orbit appear"), Left > 5 && Right > 5);

	// A Circler that is far chases first and does not circle until it is near.
	FEnemyRun Far(CenizaTest::CirclerParams(), FVector2D::ZeroVector, FVector2D(1000.0, 0.0));
	Far.FinishSpawn();
	Far.Tick();
	TestEqual(TEXT("Far away it chases"), Far.Enemy.GetPhase(), EEnemyPhase::Chase);
	TestEqual(TEXT("At full speed"), Far.Enemy.GetVelocity().X, 520.0, 1e-6);
	Far.TickUntil(EEnemyPhase::Circle);
	TestEqual(TEXT("Until it gets inside CircleRadius + margin"), Far.Enemy.GetPhase(), EEnemyPhase::Circle);
	TestTrue(TEXT("At about 500 cm"), Far.DistanceToPlayer() <= 500.0 && Far.DistanceToPlayer() > 500.0 - 520.0 * FixedStepSeconds - 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShooterDistanceTest, "CenizaYLuz.Logic.Enemy.Shooter.KeepsDistance", CENIZA_LOGIC_TEST_FLAGS)
bool FShooterDistanceTest::RunTest(const FString& Parameters)
{
	// Too close: it backs away until it is inside [600, 1000], then it aims.
	FEnemyRun Close(CenizaTest::ShooterParams(), FVector2D::ZeroVector, FVector2D(300.0, 0.0));
	Close.FinishSpawn();
	Close.Tick();
	TestEqual(TEXT("It backs away from a player that is too close"), Close.Enemy.GetVelocity().X, -260.0, 1e-6);
	Close.TickUntil(EEnemyPhase::Windup);
	TestEqual(TEXT("And aims"), Close.Enemy.GetPhase(), EEnemyPhase::Windup);
	TestTrue(TEXT("From the near edge of its preferred range"),
		Close.DistanceToPlayer() >= 600.0 && Close.DistanceToPlayer() < 600.0 + 260.0 * FixedStepSeconds + 1e-6);

	// Too far: it comes closer, but only as far as the far edge.
	FEnemyRun Far(CenizaTest::ShooterParams(), FVector2D::ZeroVector, FVector2D(1500.0, 0.0));
	Far.FinishSpawn();
	Far.Tick();
	TestEqual(TEXT("It approaches a player that is too far"), Far.Enemy.GetVelocity().X, 260.0, 1e-6);
	Far.TickUntil(EEnemyPhase::Windup);
	TestTrue(TEXT("It aims from the far edge of its range"),
		Far.DistanceToPlayer() <= 1000.0 && Far.DistanceToPlayer() > 1000.0 - 260.0 * FixedStepSeconds - 1e-6);

	// In the band: it holds its place and aims only after a short pause.
	FEnemyRun Band(CenizaTest::ShooterParams(), FVector2D::ZeroVector, FVector2D(800.0, 0.0));
	Band.FinishSpawn();
	const int32 Steps = Band.TickUntil(EEnemyPhase::Windup);
	TestEqual(TEXT("It aims after 0.4 s in place"), Steps, StepsFor(0.4));
	TestEqual(TEXT("It never moved"), Band.Position.X, 0.0, 1e-9);

	// The player can still push it back: the preferred distance is kept while the player walks.
	FEnemyRun Chase(CenizaTest::ShooterParams(), FVector2D::ZeroVector, FVector2D(800.0, 0.0));
	Chase.FinishSpawn();
	for (int32 Index = 0; Index < 20; ++Index)
	{
		Chase.Context.PlayerPos.X += 4.0;
		Chase.Tick();
	}
	TestEqual(TEXT("Moving the player does not make it fire early"), Chase.Enemy.GetPhase(), EEnemyPhase::Chase);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShooterFireTest, "CenizaYLuz.Logic.Enemy.Shooter.FiresProjectile", CENIZA_LOGIC_TEST_FLAGS)
bool FShooterFireTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run(CenizaTest::ShooterParams(), FVector2D::ZeroVector, FVector2D(800.0, 0.0));
	Run.FinishSpawn();
	Run.TickUntil(EEnemyPhase::Windup);
	TestEqual(TEXT("Nothing fired during the warning start"), Run.Shots, 0);
	const int32 Windup = Run.TickWhile(EEnemyPhase::Windup);
	TestEqual(TEXT("The warning lasts 0.8 s"), Windup, StepsFor(0.8));
	TestEqual(TEXT("Then the shot"), Run.Enemy.GetPhase(), EEnemyPhase::Active);
	TestEqual(TEXT("One projectile asked for"), Run.Shots, 1);
	TestEqual(TEXT("It reported the shot"), Run.CountEvents(ELogicEventType::ProjectileFired), 1);

	const FProjectileSpawn Shot = Run.Out.Projectile;
	TestEqual(TEXT("Speed from the data"), Shot.Speed, 550.0);
	TestEqual(TEXT("Radius from the data"), Shot.Radius, 32.0);
	TestEqual(TEXT("Lifetime from the data"), Shot.Lifetime, 4.0);
	TestEqual(TEXT("Damage from the data"), Shot.Damage, 3.0);
	TestEqual(TEXT("From this enemy"), Shot.SourceId, 1);
	TestEqual(TEXT("Aimed at the player (+X)"), Shot.Direction.X, 1.0, 1e-9);
	TestEqual(TEXT("Starting just outside its body"), Shot.Position.X, 45.0 + CenizaTest::EnemyRules().MuzzleGap, 1e-9);

	const int32 Active = Run.TickWhile(EEnemyPhase::Active);
	TestEqual(TEXT("The shot lasts 0.1 s"), Active, StepsFor(0.1));
	const int32 Recover = Run.TickWhile(EEnemyPhase::Recover);
	TestEqual(TEXT("It recovers for 1.5 s"), Recover, StepsFor(1.5));
	TestEqual(TEXT("And goes back to chasing"), Run.Enemy.GetPhase(), EEnemyPhase::Chase);
	TestEqual(TEXT("It has no contact attack"), Run.Strikes, 0);

	// The projectile it fired flies on its own and reaches the player after about 1.2 s.
	FProjectileField Field;
	TestTrue(TEXT("The field accepts it"), Field.Spawn(Shot) != INDEX_NONE);
	FProjectileTarget Target;
	Target.Position = FVector2D(800.0, 0.0);
	Target.Radius = 40.0;
	TArray<FProjectileContact> Contacts;
	int32 FlightSteps = 0;
	while (Contacts.IsEmpty() && FlightSteps < 400)
	{
		Field.Advance(FixedStepSeconds, Target, Contacts);
		++FlightSteps;
	}
	TestEqual(TEXT("It touches the player"), Contacts.Num(), 1);
	TestTrue(TEXT("After about 1.2 s of flight"), FlightSteps >= 71 && FlightSteps <= 75);
	TestEqual(TEXT("With the shooter's damage"), Contacts[0].Damage, 3.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShooterStaggerTest, "CenizaYLuz.Logic.Enemy.Shooter.StaggerCancelsShot", CENIZA_LOGIC_TEST_FLAGS)
bool FShooterStaggerTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run(CenizaTest::ShooterParams(), FVector2D::ZeroVector, FVector2D(800.0, 0.0));
	Run.FinishSpawn();
	Run.TickUntil(EEnemyPhase::Windup);
	Run.Tick(10);
	FRng Rng;
	Run.Enemy.ReceiveHit(1, 3.0, Run.Position - FVector2D(100.0, 0.0), Rng, 1, Run.Events);
	TestEqual(TEXT("The hit interrupts the aim"), Run.Enemy.GetPhase(), EEnemyPhase::Stagger);
	Run.TickWhile(EEnemyPhase::Stagger);
	TestEqual(TEXT("No projectile came out of the interrupted shot"), Run.Shots, 0);
	TestEqual(TEXT("It goes back to chasing"), Run.Enemy.GetPhase(), EEnemyPhase::Chase);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCirclerDashTest, "CenizaYLuz.Logic.Enemy.Circler.DashDoesNotHome", CENIZA_LOGIC_TEST_FLAGS)
bool FCirclerDashTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run = MakeCircling(3);
	Run.TickUntil(EEnemyPhase::Active);
	TestEqual(TEXT("Dashing"), Run.Enemy.GetPhase(), EEnemyPhase::Active);
	const FVector2D Wanted = (Run.Context.PlayerPos - Run.Position).GetSafeNormal();
	Run.Tick();
	TestTrue(TEXT("The dash points at where the player was when the warning ended"),
		Run.Enemy.GetVelocity().GetSafeNormal().Equals(Wanted, 1e-9));

	// The player steps aside: the dash does not turn and misses.
	Run.Context.PlayerPos = FVector2D(-3000.0, 2500.0);
	Run.Tick(5);
	TestTrue(TEXT("The dash keeps its line"), Run.Enemy.GetVelocity().GetSafeNormal().Equals(Wanted, 1e-9));
	Run.TickWhile(EEnemyPhase::Active);
	TestEqual(TEXT("Nothing was hit"), Run.Strikes, 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
