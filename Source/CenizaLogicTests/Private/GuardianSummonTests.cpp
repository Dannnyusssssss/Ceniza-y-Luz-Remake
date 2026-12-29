#include "CenizaAttackTurns.h"
#include "CenizaCombatTestSupport.h"
#include "CenizaGuardianSiege.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

/* The enemies the boss calls: when, where and what they are like. */

CENIZA_WORLD_TEST(FSummonStageTest, "CenizaYLuz.Logic.GuardianSummon.TheChangeOfStageCallsOneOfEach")
{
	FSiege Siege;
	TestTrue(TEXT("Awake"), Siege.RunUntil(EGuardianPhase::Stalk));
	Siege.Run(10.0);
	TestTrue(TEXT("Nothing in the first stage"), Siege.Called.IsEmpty());
	Siege.HitDownTo(210.0);
	if (!TestEqual(TEXT("Two, at once"), Siege.Called.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("A Brumilla and an Acechador"),
		Siege.Called[0].Kind == SummonKinds::Brumilla && Siege.Called[1].Kind == SummonKinds::Acechador);
	TestEqual(TEXT("Told"), Siege.Count(ELogicEventType::BossSummoned), 1);
	const FBox2D Room = Siege.Fight.Boss.GetRoom();
	for (const FGuardianSummonOrder& Order : Siege.Called)
	{
		TestEqual(TEXT("Half their health"), Order.HealthFactor, 0.5);
		TestTrue(TEXT("Away from the player"), FVector2D::Distance(Order.Position, Siege.Fight.Player) >= 400.0);
		TestTrue(TEXT("Inside the room, off its walls"), Room.ExpandBy(-99.0).IsInsideOrOn(Order.Position));
		TestTrue(TEXT("Not inside the boss"), FVector2D::Distance(Order.Position, Siege.Fight.Boss.GetPosition()) >= 230.0);
		const FVector2D Toward = Siege.Fight.Player - Order.Position;
		TestEqual(TEXT("Facing the player"), Order.Yaw, FMath::Atan2(Toward.Y, Toward.X), 1.0e-9);
	}
	TestTrue(TEXT("Apart"), FVector2D::Distance(Siege.Called[0].Position, Siege.Called[1].Position) >= 200.0);
	Siege.Run(20.0);
	TestEqual(TEXT("Only once"), Siege.Called.Num(), 2);
	return true;
}

CENIZA_WORLD_TEST(FSummonSecondTest, "CenizaYLuz.Logic.GuardianSummon.UnderTheSecondShareItCallsAgainIfNoneIsLeft")
{
	FSiege Siege;
	TestTrue(TEXT("Second stage"), Siege.ToSecondStage());
	Siege.Alive = 0;
	Siege.Tick();
	TestEqual(TEXT("Not just for running out"), Siege.Called.Num(), 2);
	TestTrue(TEXT("Still above"), Siege.BreakAndHitDownTo(148.0));
	TestEqual(TEXT("Not yet"), Siege.Called.Num(), 2);
	Siege.HitDownTo(147.0);
	TestEqual(TEXT("At 35 per cent, two more"), Siege.Called.Num(), 4);
	Siege.Alive = 0;
	Siege.HitDownTo(60.0);
	Siege.Run(5.0);
	TestEqual(TEXT("Never a third time"), Siege.Called.Num(), 4);
	return true;
}

CENIZA_WORLD_TEST(FSummonSomeLeftTest, "CenizaYLuz.Logic.GuardianSummon.WithOneLeftThereIsNoSecondCall")
{
	FSiege Siege;
	TestTrue(TEXT("Second stage"), Siege.ToSecondStage());
	Siege.Alive = 1;
	TestTrue(TEXT("Under 35 per cent"), Siege.BreakAndHitDownTo(120.0));
	TestEqual(TEXT("None"), Siege.Called.Num(), 2);
	Siege.Alive = 0;
	Siege.Run(5.0);
	TestEqual(TEXT("Nor once it falls: the moment passed"), Siege.Called.Num(), 2);
	return true;
}

CENIZA_WORLD_TEST(FSummonOneBlowTest, "CenizaYLuz.Logic.GuardianSummon.OneBlowAcrossBothSharesCallsOnce")
{
	FSiege Siege;
	TestTrue(TEXT("Awake and whole"), Siege.RunUntil(EGuardianPhase::Stalk));
	Siege.HitDownTo(100.0);
	TestEqual(TEXT("Two, not four"), Siege.Called.Num(), 2);
	TestEqual(TEXT("One call"), Siege.Count(ELogicEventType::BossSummoned), 1);
	Siege.Alive = 0;
	TestTrue(TEXT("Again able to be hit"), Siege.RunUntil(EGuardianPhase::Stalk));
	Siege.Run(5.0);
	TestEqual(TEXT("The second call was used up"), Siege.Called.Num(), 2);

	// All the way down in one: nothing to call.
	FSiege Killed;
	TestTrue(TEXT("Awake"), Killed.RunUntil(EGuardianPhase::Stalk));
	Killed.HitDownTo(0.0);
	Killed.Run(5.0);
	TestTrue(TEXT("Nothing, and open"), Killed.Called.IsEmpty() && !Killed.Encounter.IsSealed());
	return true;
}

CENIZA_WORLD_TEST(FSummonLimitTest, "CenizaYLuz.Logic.GuardianSummon.NeverMoreThanTheLimitAlive")
{
	FGuardianEncounterParams Params = SiegeNumbers();
	Params.Brumillas = 2;
	Params.Acechadores = 2;
	FSiege Siege(Params);
	TestTrue(TEXT("Second stage"), Siege.ToSecondStage());
	TestEqual(TEXT("Two of the four asked"), Siege.Alive, 2);

	FSiege Crowded;
	TestTrue(TEXT("Awake"), Crowded.RunUntil(EGuardianPhase::Stalk));
	Crowded.Alive = 1;
	Crowded.HitDownTo(200.0);
	TestEqual(TEXT("Only the one that fits"), Crowded.Called.Num(), 1);
	return true;
}

CENIZA_WORLD_TEST(FSummonFloorTest, "CenizaYLuz.Logic.GuardianSummon.OnlyOnClearFloorAndTheSameWithTheSameSeed")
{
	const auto Spots = [this](uint64 Seed, TFunction<bool(const FVector2D&)> Floor)
	{
		FSiege Siege(SiegeNumbers(), Seed);
		Siege.Floor = MoveTemp(Floor);
		TestTrue(TEXT("Second stage"), Siege.ToSecondStage());
		return Siege.Called;
	};
	const auto Half = [](const FVector2D& At) { return At.Y > 200.0; };
	const TArray<FGuardianSummonOrder> First = Spots(3, Half);
	const TArray<FGuardianSummonOrder> Again = Spots(3, Half);
	if (!TestTrue(TEXT("Two each time"), First.Num() == 2 && Again.Num() == 2))
	{
		return false;
	}
	for (int32 Index = 0; Index < 2; ++Index)
	{
		TestTrue(TEXT("On the floor the world allows"), First[Index].Position.Y > 200.0);
		TestTrue(TEXT("Same seed, same spot"), First[Index].Position.Equals(Again[Index].Position, 1.0e-9));
	}
	// A patch so small the draws miss it: the search in order finds it.
	const TArray<FGuardianSummonOrder> Narrow = Spots(3, [](const FVector2D& At) { return At.X > 1399.0 && At.Y > 699.0; });
	TestEqual(TEXT("One fits in the corner"), Narrow.Num(), 1);
	TestTrue(TEXT("Nowhere to stand: nothing appears"), Spots(3, [](const FVector2D&) { return false; }).IsEmpty());
	return true;
}

CENIZA_WORLD_TEST(FSummonClosedRoomTest, "CenizaYLuz.Logic.GuardianSummon.TheClosedRoomIsNotClosedToThem")
{
	const FBox2D Closed = Box(900.0, 0.0, 600.0, 800.0);
	FEnemy Enemy;
	Enemy.Spawn(1, CenizaTest::ChargerParams(), CenizaTest::EnemyRules(), FVector2D(900.0, 0.0), 0.0, false, 0.5);
	Enemy.MarkSummoned();
	TestEqual(TEXT("Half the health of its kind"), Enemy.GetHealth(), 10.0);
	FEnemyContext Context;
	Context.PlayerPos = FVector2D(1000.0, 0.0);
	Context.PlayerRadius = 40.0;
	Context.ClosedRoom = Closed;
	FRng Rng(1);
	TArray<FLogicEvent> Events;
	FEnemyOutput Out;
	int32 Strikes = 0;
	int32 Step = 0;
	for (; Step < CenizaTest::StepsFor(0.7); ++Step)
	{
		Enemy.Step(TestDt, Context, Rng, Step, Events, Out);
		Strikes += Out.bStrike ? 1 : 0;
	}
	TestTrue(TEXT("Still rising: no blow and no harm to it"),
		Enemy.GetPhase() == EEnemyPhase::Spawning && Strikes == 0 && Enemy.ReceiveHit(1, 5.0, Context.PlayerPos, Rng, Step, Events) == 0.0);
	for (; Step < CenizaTest::StepsFor(3.0); ++Step)
	{
		Enemy.Step(TestDt, Context, Rng, Step, Events, Out);
		Strikes += Out.bStrike ? 1 : 0;
	}
	TestTrue(TEXT("Then it goes for the player in the room"), Strikes > 0);
	TestFalse(TEXT("It is not shut out"), Enemy.IsShutOut(Context));
	Enemy.Spawn(2, CenizaTest::ChargerParams(), CenizaTest::EnemyRules(), FVector2D(900.0, 0.0), 0.0, false);
	TestTrue(TEXT("The same body reused for another one is"), Enemy.IsShutOut(Context) && !Enemy.IsSummoned());
	return true;
}

CENIZA_WORLD_TEST(FSummonTurnsTest, "CenizaYLuz.Logic.GuardianSummon.TheyTakeTurnsToAttack")
{
	const FVector2D Player(1000.0, 0.0);
	FEnemy Enemies[3];
	TArray<FEnemy*> List;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Enemies[Index].Spawn(
			10 + Index, CenizaTest::ChargerParams(), CenizaTest::EnemyRules(), Player + FVector2D(150.0, 40.0 * Index), 0.0, false);
		Enemies[Index].MarkSummoned();
		List.Add(&Enemies[Index]);
	}
	FEnemyContext Context;
	Context.PlayerPos = Player;
	Context.PlayerRadius = 40.0;
	Context.ClosedRoom = Box(900.0, 0.0, 600.0, 800.0);
	FRng Rng(5);
	TArray<FLogicEvent> Events;
	FEnemyOutput Out;
	int32 Most = 0;
	for (int32 Step = 0; Step < CenizaTest::StepsFor(10.0); ++Step)
	{
		AssignAttackTurns(List, Context, FEnemyTactics(), Rng);
		int32 Attacking = 0;
		for (FEnemy* Enemy : List)
		{
			Enemy->Step(TestDt, Context, Rng, Step, Events, Out);
			Attacking += Enemy->IsAttacking() ? 1 : 0;
		}
		Most = FMath::Max(Most, Attacking);
	}
	TestEqual(TEXT("Two at once at most, and they do attack"), Most, 2);
	return true;
}

CENIZA_WORLD_TEST(FSummonNoSparksTest, "CenizaYLuz.Logic.GuardianSummon.DefeatingThemLeavesNoSparks")
{
	FEnemy Enemy;
	Enemy.Spawn(1, CenizaTest::ChargerParams(), CenizaTest::EnemyRules(), FVector2D::ZeroVector, 0.0, false);
	Enemy.MarkSummoned();
	FRng Rng(9);
	FRng Untouched(9);
	TArray<FLogicEvent> Events;
	FEnemyContext Context;
	Context.PlayerPos = FVector2D(500.0, 0.0);
	FEnemyOutput Out;
	for (int32 Step = 0; Step < CenizaTest::StepsFor(1.0); ++Step)
	{
		Enemy.Step(TestDt, Context, Untouched, Step, Events, Out);
	}
	Events.Reset();
	TestTrue(TEXT("Beaten by a blow"), Enemy.ReceiveHit(1, 100.0, Context.PlayerPos, Rng, 100, Events) > 0.0);
	TestEqual(TEXT("It counts as defeated"), CountEvents(Events, ELogicEventType::EntityDefeated), 1);
	TestEqual(TEXT("No sparks"), CountEvents(Events, ELogicEventType::SparksDropped), 0);
	return true;
}

CENIZA_WORLD_TEST(FSummonVanishTest, "CenizaYLuz.Logic.GuardianSummon.DismissedTheyFadeIntoAshWithoutRewards")
{
	for (const double Wait : {0.1, 1.5})
	{
		FEnemy Enemy;
		Enemy.Spawn(1, CenizaTest::ChargerParams(), CenizaTest::EnemyRules(), FVector2D::ZeroVector, 0.0, false);
		Enemy.MarkSummoned();
		FRng Rng(2);
		TArray<FLogicEvent> Events;
		FEnemyContext Context;
		Context.PlayerPos = FVector2D(150.0, 0.0);
		Context.PlayerRadius = 40.0;
		FEnemyOutput Out;
		int32 Step = 0;
		for (; Step < CenizaTest::StepsFor(Wait); ++Step)
		{
			Enemy.Step(TestDt, Context, Rng, Step, Events, Out);
		}
		Events.Reset();
		Enemy.Vanish();
		TestTrue(TEXT("Fading, out of reach"), Enemy.GetPhase() == EEnemyPhase::Dying && !Enemy.IsHittable() && !Enemy.IsAlive());
		int32 Strikes = 0;
		for (const int32 End = Step + CenizaTest::StepsFor(1.0); Step < End; ++Step)
		{
			Enemy.Step(TestDt, Context, Rng, Step, Events, Out);
			Strikes += Out.bStrike ? 1 : 0;
		}
		TestTrue(TEXT("Gone"), Enemy.IsDead());
		TestTrue(TEXT("No blow, no defeat, no sparks"), Strikes == 0 && Events.IsEmpty());
		Enemy.Vanish();
		TestTrue(TEXT("Nothing on one already gone"), Enemy.IsDead());
	}
	return true;
}

CENIZA_WORLD_TEST(FRisingRoamerTest, "CenizaYLuz.Logic.GuardianSummon.AComeBackEnemyRisesWithoutBeingAlerted")
{
	FEnemy Enemy;
	Enemy.Spawn(1, CenizaTest::ChargerParams(), CenizaTest::EnemyRules(), FVector2D::ZeroVector, 0.0, true);
	TestTrue(TEXT("Coming into a zone it is already there"), Enemy.GetPhase() == EEnemyPhase::Idle);
	Enemy.Rise();
	TestTrue(TEXT("Coming back it rises"), Enemy.GetPhase() == EEnemyPhase::Spawning && !Enemy.IsAlerted() && !Enemy.IsHittable());
	FEnemyContext Context;
	Context.PlayerPos = FVector2D(3000.0, 0.0);
	FRng Rng(4);
	TArray<FLogicEvent> Events;
	FEnemyOutput Out;
	for (int32 Step = 0; Step < CenizaTest::StepsFor(1.0); ++Step)
	{
		Enemy.Step(TestDt, Context, Rng, Step, Events, Out);
	}
	TestTrue(TEXT("And then rests, not alerted"), Enemy.GetPhase() == EEnemyPhase::Idle && !Enemy.IsAlerted() && Enemy.IsHittable());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
