#include "CenizaCombatTestSupport.h"
#include "CenizaEnemy.h"
#include "CenizaTestFlags.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using CenizaTest::FEnemyRun;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemySpawnTest, "CenizaYLuz.Logic.Enemy.SpawnAndRoaming", CENIZA_LOGIC_TEST_FLAGS)
bool FEnemySpawnTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(0.0, 3000.0));
	TestEqual(TEXT("Rises from the mist"), Run.Enemy.GetPhase(), EEnemyPhase::Spawning);
	TestFalse(TEXT("It cannot be hit while it appears"), Run.Enemy.IsHittable());
	TestTrue(TEXT("But it is alive"), Run.Enemy.IsAlive());
	FRng Rng;
	TestEqual(TEXT("A blow does nothing while it appears"), Run.Enemy.ReceiveHit(1, 5.0, FVector2D(-50.0, 0.0), Rng, 1, Run.Events), 0.0);
	TestEqual(TEXT("Full health"), Run.Enemy.GetHealth(), 20.0);

	const int32 Steps = Run.TickUntil(EEnemyPhase::Chase);
	TestEqual(TEXT("It starts chasing after SpawnTime (0.8 s)"), Steps, CenizaTest::StepsFor(0.8));
	TestTrue(TEXT("Now it can be hit"), Run.Enemy.IsHittable());

	// A roaming enemy (of a zone) waits, Idle, until it sees the player.
	FEnemyRun Roaming(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(2000.0, 0.0), true);
	TestEqual(TEXT("Roaming enemies start Idle"), Roaming.Enemy.GetPhase(), EEnemyPhase::Idle);
	Roaming.Tick(60);
	TestEqual(TEXT("Still Idle with the player out of sight"), Roaming.Enemy.GetPhase(), EEnemyPhase::Idle);
	TestEqual(TEXT("And not moving"), Roaming.Enemy.GetVelocity().Size(), 0.0);
	Roaming.Context.PlayerPos = FVector2D(1000.0, 0.0);
	Roaming.Tick();
	TestEqual(TEXT("It sees the player inside DetectRange"), Roaming.Enemy.GetPhase(), EEnemyPhase::Chase);
	TestTrue(TEXT("And stays alerted"), Roaming.Enemy.IsAlerted());

	// More health for a later loop of waves: scaled, never below 1.
	FEnemy Strong;
	Strong.Spawn(2, CenizaTest::ChargerParams(), CenizaTest::EnemyRules(), FVector2D::ZeroVector, 0.0, false, 1.3);
	TestEqual(TEXT("Health scaled by the factor"), Strong.GetMaxHealth(), 26.0);
	FEnemy Weak;
	Weak.Spawn(3, CenizaTest::ChargerParams(), CenizaTest::EnemyRules(), FVector2D::ZeroVector, 0.0, false, 0.001);
	TestEqual(TEXT("Never below one"), Weak.GetMaxHealth(), 1.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyLoseInterestTest, "CenizaYLuz.Logic.Enemy.LoseInterest", CENIZA_LOGIC_TEST_FLAGS)
bool FEnemyLoseInterestTest::RunTest(const FString& Parameters)
{
	// Detect 1100 x factor 1.6 = 1760.
	FEnemyRun Roaming(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(1000.0, 0.0), true);
	Roaming.Tick(2);
	TestEqual(TEXT("Chasing"), Roaming.Enemy.GetPhase(), EEnemyPhase::Chase);
	Roaming.Context.PlayerPos = FVector2D(Roaming.Position.X + 1700.0, 0.0);
	Roaming.Tick();
	TestEqual(TEXT("Still chasing inside the loss distance"), Roaming.Enemy.GetPhase(), EEnemyPhase::Chase);
	Roaming.Context.PlayerPos = FVector2D(Roaming.Position.X + 1800.0, 0.0);
	Roaming.Tick();
	TestEqual(TEXT("A roaming enemy loses interest beyond DetectRange x LoseInterestFactor"), Roaming.Enemy.GetPhase(), EEnemyPhase::Idle);
	TestFalse(TEXT("No longer alerted"), Roaming.Enemy.IsAlerted());

	// One that came out of the mist for the arena never loses interest.
	FEnemyRun Arena(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(5000.0, 0.0));
	Arena.FinishSpawn();
	Arena.Tick(30);
	TestEqual(TEXT("An arena enemy keeps chasing from afar"), Arena.Enemy.GetPhase(), EEnemyPhase::Chase);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyClosedRoomTest, "CenizaYLuz.Logic.Enemy.StaysOutOfABossFight", CENIZA_LOGIC_TEST_FLAGS)
bool FEnemyClosedRoomTest::RunTest(const FString& Parameters)
{
	// A room ahead of the enemy; the player waits before its door, then goes in.
	FEnemyRun Run(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(500.0, 0.0), true);
	Run.Context.ClosedRoom = FBox2D(FVector2D(600.0, -800.0), FVector2D(2000.0, 800.0));
	Run.Tick(2);
	TestEqual(TEXT("Outside the room it is chased as always"), Run.Enemy.GetPhase(), EEnemyPhase::Chase);
	Run.Context.PlayerPos = FVector2D(700.0, 0.0);
	Run.Tick();
	TestEqual(TEXT("Inside it is lost from sight"), Run.Enemy.GetPhase(), EEnemyPhase::Idle);
	Run.Tick(120);
	TestEqual(TEXT("And not seen again, however close"), Run.Enemy.GetPhase(), EEnemyPhase::Idle);
	TestEqual(TEXT("No attack"), Run.Strikes, 0);
	Run.Context.PlayerPos = FVector2D(500.0, 0.0);
	Run.Tick(2);
	TestEqual(TEXT("Back outside, chased again"), Run.Enemy.GetPhase(), EEnemyPhase::Chase);
	Run.Context.PlayerPos = FVector2D(700.0, 0.0);
	Run.Context.ClosedRoom = FBox2D(ForceInit);
	Run.Tick(2);
	TestEqual(TEXT("With the boss beaten the room is like any other place"), Run.Enemy.GetPhase(), EEnemyPhase::Chase);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyTurnRateTest, "CenizaYLuz.Logic.Enemy.TurnRateLimited", CENIZA_LOGIC_TEST_FLAGS)
bool FEnemyTurnRateTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(0.0, 2000.0));
	Run.FinishSpawn();
	TestEqual(TEXT("Facing +X"), Run.Enemy.GetYaw(), 0.0);
	Run.Tick();
	const double PerStep = 7.0 * FixedStepSeconds;
	TestEqual(TEXT("One step turns at most TurnRate x dt"), Run.Enemy.GetYaw(), PerStep, 1e-9);
	TestEqual(TEXT("The previous yaw is kept for interpolation"), Run.Enemy.GetPreviousYaw(), 0.0, 1e-9);
	Run.Tick(30);
	TestEqual(TEXT("It ends up facing the player (+Y)"), Run.Enemy.GetYaw(), UE_DOUBLE_HALF_PI, 1e-9);

	// A target behind it: it turns the short way and ends up facing it.
	FEnemyRun Wrap(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(-1000.0, -100.0));
	Wrap.FinishSpawn();
	Wrap.Tick(40);
	const double Wanted = FMath::Atan2(-100.0, -1000.0);
	TestEqual(TEXT("Faces a target behind it"), Wrap.Enemy.GetYaw(), Wanted, 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyChaseTest, "CenizaYLuz.Logic.Enemy.ChaseIntent", CENIZA_LOGIC_TEST_FLAGS)
bool FEnemyChaseTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run(CenizaTest::ChargerParams(), FVector2D(100.0, 100.0), FVector2D(100.0, 1100.0));
	Run.FinishSpawn();
	Run.Tick();
	const FVector2D Wish = Run.Enemy.GetVelocity();
	TestEqual(TEXT("It wants to go toward the player at its speed"), Wish.Y, 220.0, 1e-6);
	TestEqual(TEXT("Not sideways"), Wish.X, 0.0, 1e-6);
	TestFalse(TEXT("Not a committed lunge"), Run.Enemy.IsMovementCommitted());

	// The real position comes back in: when the engine could not move the body, the intent is still computed from where it is.
	Run.Enemy.SetPosition(FVector2D(100.0, 500.0));
	Run.Position = FVector2D(100.0, 500.0);
	Run.Tick();
	TestEqual(TEXT("Same intent from the real position"), Run.Enemy.GetVelocity().Y, 220.0, 1e-6);

	// The logic never moves the body by itself: without the game layer's SetPosition the position is the same.
	FEnemy Alone;
	Alone.Spawn(1, CenizaTest::ChargerParams(), CenizaTest::EnemyRules(), FVector2D(7.0, 8.0), 0.0, true);
	FRng Rng;
	FEnemyContext Context;
	Context.PlayerPos = FVector2D(500.0, 8.0);
	TArray<FLogicEvent> Events;
	FEnemyOutput Out;
	for (int32 Index = 0; Index < 10; ++Index)
	{
		Alone.Step(FixedStepSeconds, Context, Rng, Index, Events, Out);
	}
	TestTrue(TEXT("The position only changes through SetPosition"), Alone.GetPosition() == FVector2D(7.0, 8.0));

	// A bad delta does nothing.
	const EEnemyPhase Before = Alone.GetPhase();
	Alone.Step(std::numeric_limits<double>::quiet_NaN(), Context, Rng, 11, Events, Out);
	Alone.Step(-1.0, Context, Rng, 12, Events, Out);
	TestEqual(TEXT("Not a number or negative time: no change"), Alone.GetPhase(), Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyStaggerKnockbackTest, "CenizaYLuz.Logic.Enemy.StaggerAndKnockback", CENIZA_LOGIC_TEST_FLAGS)
bool FEnemyStaggerKnockbackTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(0.0, 3000.0));
	Run.FinishSpawn();
	Run.Tick(5);
	FRng Rng;
	const double Dealt = Run.Enemy.ReceiveHit(1, 5.0, Run.Position - FVector2D(100.0, 0.0), Rng, 50, Run.Events);
	TestEqual(TEXT("It took 5"), Dealt, 5.0);
	TestEqual(TEXT("Health 15"), Run.Enemy.GetHealth(), 15.0);
	TestEqual(TEXT("A staggerable enemy is interrupted"), Run.Enemy.GetPhase(), EEnemyPhase::Stagger);
	TestEqual(TEXT("It reports the stagger"), Run.CountEvents(ELogicEventType::EnemyStaggered), 1);

	const FVector2D Before = Run.Position;
	const int32 Steps = Run.TickWhile(EEnemyPhase::Stagger);
	TestEqual(TEXT("The stagger lasts 0.35 s"), Steps, CenizaTest::StepsFor(0.35));
	TestEqual(TEXT("Then it chases again"), Run.Enemy.GetPhase(), EEnemyPhase::Chase);
	const double Pushed = Run.Position.X - Before.X;
	TestTrue(TEXT("The push went away from the blow (+X), about 500/12 cm"), Pushed > 30.0 && Pushed < 40.0);
	TestEqual(TEXT("Not sideways while staggered"), Run.Position.Y - Before.Y, 0.0, 1e-9);

	Run.Tick(30);
	TestTrue(TEXT("The push is over: only its own chase remains"), Run.Enemy.GetVelocity().X < 1.0);

	// A partial push: KnockbackTaken scales it.
	FEnemyParams Heavy = CenizaTest::ChargerParams();
	Heavy.KnockbackTaken = 0.5;
	FEnemyRun Half(Heavy, FVector2D::ZeroVector, FVector2D(0.0, 3000.0));
	Half.FinishSpawn();
	Half.Enemy.ReceiveHit(1, 5.0, FVector2D(-100.0, 0.0), Rng, 1, Half.Events);
	TestEqual(TEXT("The push is scaled by KnockbackTaken"), Half.Enemy.GetVelocity().X, 250.0, 1e-6);

	// Unstaggerable ones: see the Brute test. A hit in the middle of the attack does not interrupt it either.
	FEnemyRun Attack(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(150.0, 0.0));
	Attack.FinishSpawn();
	Attack.TickUntil(EEnemyPhase::Windup);
	Attack.Enemy.ReceiveHit(1, 1.0, FVector2D(-100.0, 0.0), Rng, 1, Attack.Events);
	TestEqual(TEXT("A hit during the warning interrupts it"), Attack.Enemy.GetPhase(), EEnemyPhase::Stagger);
	Attack.TickUntil(EEnemyPhase::Active);
	TestEqual(TEXT("It got to the attack after all"), Attack.Enemy.GetPhase(), EEnemyPhase::Active);
	Attack.Enemy.ReceiveHit(2, 1.0, FVector2D(-100.0, 0.0), Rng, 1, Attack.Events);
	TestEqual(TEXT("A hit during the attack does not interrupt it"), Attack.Enemy.GetPhase(), EEnemyPhase::Active);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyOneHitPerSwingTest, "CenizaYLuz.Logic.Enemy.OneHitPerSwing", CENIZA_LOGIC_TEST_FLAGS)
bool FEnemyOneHitPerSwingTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(0.0, 3000.0));
	Run.FinishSpawn();
	FRng Rng;
	const FVector2D From(-100.0, 0.0);
	TestEqual(TEXT("The first blow of swing 3 hurts"), Run.Enemy.ReceiveHit(3, 4.0, From, Rng, 1, Run.Events), 4.0);
	TestEqual(TEXT("The same swing does not hurt twice"), Run.Enemy.ReceiveHit(3, 4.0, From, Rng, 2, Run.Events), 0.0);
	TestEqual(TEXT("Health after one blow"), Run.Enemy.GetHealth(), 16.0);
	TestEqual(TEXT("The next swing does"), Run.Enemy.ReceiveHit(4, 4.0, From, Rng, 3, Run.Events), 4.0);
	TestEqual(TEXT("Zero damage is nothing"), Run.Enemy.ReceiveHit(5, 0.0, From, Rng, 4, Run.Events), 0.0);
	TestEqual(TEXT("Negative damage is nothing"), Run.Enemy.ReceiveHit(5, -2.0, From, Rng, 4, Run.Events), 0.0);
	TestEqual(
		TEXT("Not a number is nothing"), Run.Enemy.ReceiveHit(5, std::numeric_limits<double>::quiet_NaN(), From, Rng, 4, Run.Events), 0.0);
	TestEqual(TEXT("Two hit events"), Run.CountEvents(ELogicEventType::HitLanded), 2);
	TestEqual(TEXT("The event names the enemy"), Run.Events[0].TargetId, 1);
	TestEqual(TEXT("And carries the damage"), Run.Events[0].Value, 4.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyDeathTest, "CenizaYLuz.Logic.Enemy.DefeatAndDissolve", CENIZA_LOGIC_TEST_FLAGS)
bool FEnemyDeathTest::RunTest(const FString& Parameters)
{
	FEnemyRun Run(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(0.0, 3000.0));
	Run.FinishSpawn();
	FRng Rng(5);
	const double Dealt = Run.Enemy.ReceiveHit(1, 500.0, FVector2D(-100.0, 0.0), Rng, 7, Run.Events);
	TestEqual(TEXT("The blow takes only the health that was left"), Dealt, 20.0);
	TestEqual(TEXT("Zero health"), Run.Enemy.GetHealth(), 0.0);
	TestEqual(TEXT("Fading"), Run.Enemy.GetPhase(), EEnemyPhase::Dying);
	TestFalse(TEXT("No longer alive"), Run.Enemy.IsAlive());
	TestEqual(TEXT("Defeated once"), Run.CountEvents(ELogicEventType::EntityDefeated), 1);
	TestEqual(TEXT("Sparks dropped once"), Run.CountEvents(ELogicEventType::SparksDropped), 1);
	float Sparks = -1.0f;
	for (const FLogicEvent& Event : Run.Events)
	{
		if (Event.Type == ELogicEventType::SparksDropped)
		{
			Sparks = Event.Value;
			TestEqual(TEXT("The sparks event names the enemy"), Event.SourceId, 1);
		}
	}
	TestTrue(TEXT("2 or 3 sparks"), Sparks >= 2.0f && Sparks <= 3.0f);
	TestEqual(TEXT("A fading enemy takes no blows"), Run.Enemy.ReceiveHit(2, 5.0, FVector2D(-100.0, 0.0), Rng, 8, Run.Events), 0.0);
	TestEqual(TEXT("No second defeat"), Run.CountEvents(ELogicEventType::EntityDefeated), 1);

	Run.Tick(27);
	TestEqual(TEXT("Halfway through the fade"), Run.Enemy.GetDissolveProgress(), 0.5, 0.02);
	TestEqual(TEXT("Still dying"), Run.Enemy.GetPhase(), EEnemyPhase::Dying);
	const int32 Steps = 27 + Run.TickWhile(EEnemyPhase::Dying);
	TestEqual(TEXT("It is gone after DissolveTime (0.9 s)"), Steps, CenizaTest::StepsFor(0.9));
	TestTrue(TEXT("Dead"), Run.Enemy.IsDead());
	TestEqual(TEXT("Fade complete"), Run.Enemy.GetDissolveProgress(), 1.0);
	Run.Tick(10);
	TestEqual(TEXT("A dead enemy does nothing"), Run.Enemy.GetVelocity().Size(), 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyPlayerDownTest, "CenizaYLuz.Logic.Enemy.PlayerDefeated", CENIZA_LOGIC_TEST_FLAGS)
bool FEnemyPlayerDownTest::RunTest(const FString& Parameters)
{
	// In the warning: it gives up and stands still.
	FEnemyRun Warning(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(150.0, 0.0));
	Warning.FinishSpawn();
	Warning.TickUntil(EEnemyPhase::Windup);
	Warning.Context.bPlayerAlive = false;
	Warning.Tick();
	TestEqual(TEXT("No attack on a player who is down: back to Idle"), Warning.Enemy.GetPhase(), EEnemyPhase::Idle);
	Warning.Tick(120);
	TestEqual(TEXT("It stays there"), Warning.Enemy.GetPhase(), EEnemyPhase::Idle);
	TestEqual(TEXT("Without moving"), Warning.Enemy.GetVelocity().Size(), 0.0);
	TestEqual(TEXT("And without striking"), Warning.Strikes, 0);

	// In mid-attack: it finishes the attack without harm.
	FEnemyRun Attack(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(60.0, 0.0));
	Attack.FinishSpawn();
	Attack.TickUntil(EEnemyPhase::Active);
	Attack.Context.bPlayerAlive = false;
	Attack.TickUntil(EEnemyPhase::Recover);
	TestEqual(TEXT("The attack ends"), Attack.Enemy.GetPhase(), EEnemyPhase::Recover);
	TestEqual(TEXT("Without having hurt anyone"), Attack.Strikes, 0);

	// When the player comes back (retry), the enemy that had seen it goes on chasing.
	Attack.Context.bPlayerAlive = true;
	Attack.Context.PlayerPos = FVector2D(900.0, 0.0);
	Attack.TickUntil(EEnemyPhase::Chase);
	TestEqual(TEXT("Chasing again"), Attack.Enemy.GetPhase(), EEnemyPhase::Chase);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
