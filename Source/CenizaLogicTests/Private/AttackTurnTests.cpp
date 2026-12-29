#include "CenizaTacticsTestSupport.h"
#include "CenizaTestFlags.h"
#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using CenizaTest::FGroup;

/* Attack turns: never more than the limit, none lost on any way out, fair and the same with the same seed. */

CENIZA_WORLD_TEST(FTurnsTwoAtOnceTest, "CenizaYLuz.Logic.Tactics.Turns.NeverMoreThanTwoAndEveryoneGetsOne")
{
	FGroup Group;
	CenizaTest::AddRing(Group, CenizaTest::ChargerParams(), 6, 500.0);
	Group.Run(40.0);
	TestEqual(TEXT("Two at once and never a third"), Group.MostAttackers, 2);
	for (int32 Index = 0; Index < 6; ++Index)
	{
		TestTrue(FString::Printf(TEXT("Enemy %d attacked, more than once"), Index + 1), Group.CountWindups(Index) >= 2);
	}
	return true;
}

CENIZA_WORLD_TEST(FTurnsOneHeavyTest, "CenizaYLuz.Logic.Tactics.Turns.OneHeavyAndOneLight")
{
	FGroup Group;
	CenizaTest::AddRing(Group, CenizaTest::BruteParams(), 2, 450.0);
	CenizaTest::AddRing(Group, CenizaTest::ChargerParams(), 3, 500.0, 0.6);
	Group.Run(40.0);
	TestEqual(TEXT("Never two heavy ones"), Group.MostHeavy, 1);
	TestTrue(TEXT("Never more than two"), Group.MostAttackers <= 2);
	for (int32 Index = 0; Index < 5; ++Index)
	{
		TestTrue(FString::Printf(TEXT("Enemy %d had its turn"), Index + 1), Group.CountWindups(Index) >= 1);
	}
	return true;
}

CENIZA_WORLD_TEST(FTurnsHeavyOnlyTest, "CenizaYLuz.Logic.Tactics.Turns.HeavyOnesGoOneByOne")
{
	FGroup Group;
	CenizaTest::AddRing(Group, CenizaTest::BruteParams(), 3, 500.0);
	Group.Run(40.0);
	TestEqual(TEXT("One at a time"), Group.MostAttackers, 1);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		TestTrue(FString::Printf(TEXT("Heavy %d attacked"), Index + 1), Group.CountWindups(Index) >= 1);
	}
	return true;
}

CENIZA_WORLD_TEST(FTurnsRotationTest, "CenizaYLuz.Logic.Tactics.Turns.TheLongestWaitingGoesFirst")
{
	FGroup Group;
	Group.Rules.Tactics.MaxAttackers = 1;
	CenizaTest::AddRing(Group, CenizaTest::ChargerParams(), 3, 300.0);
	Group.Run(30.0);
	if (!TestTrue(TEXT("Enough attacks to see the order"), Group.Windups.Num() >= 9))
	{
		return false;
	}
	for (int32 Index = 3; Index < 9; ++Index)
	{
		TestEqual(FString::Printf(TEXT("Attack %d repeats the round"), Index), Group.Windups[Index].Key, Group.Windups[Index - 3].Key);
	}
	TestTrue(TEXT("Three different ones in a round"), Group.Windups[0].Key != Group.Windups[1].Key &&
														  Group.Windups[1].Key != Group.Windups[2].Key &&
														  Group.Windups[0].Key != Group.Windups[2].Key);
	return true;
}

namespace
{
	/** Two chargers beside the player and one turn: A has it (Holder), B waits. */
	struct FOneTurn
	{
		FGroup Group;
		int32 Holder = INDEX_NONE;
		int32 Waiter = INDEX_NONE;

		explicit FOneTurn(const FEnemyParams& Params = CenizaTest::ChargerParams(), bool bRoaming = false)
		{
			Group.Rules.Tactics.MaxAttackers = 1;
			Group.Add(Params, FVector2D(150.0, 0.0), bRoaming);
			Group.Add(CenizaTest::ChargerParams(), FVector2D(-150.0, 0.0), bRoaming);
			for (int32 Step = 0; Step < 600 && Group.Attacker() == INDEX_NONE; ++Step)
			{
				Group.Tick();
			}
			Holder = Group.Attacker();
			Waiter = Holder == 0 ? 1 : 0;
			// Time for the other to come round to its waiting place.
			Group.Run(0.2);
		}

		/** True if the one that waited starts its warning within a short while (it may have to walk in). */
		bool WaiterGoes() { return Group.RunUntilWindup(Waiter, 4.0); }
	};
} // namespace

CENIZA_WORLD_TEST(FTurnsFreedByEndingTest, "CenizaYLuz.Logic.Tactics.Turns.FreedWhenTheAttackEnds")
{
	FOneTurn Fight;
	TestTrue(TEXT("One holds it"), Fight.Holder != INDEX_NONE && Fight.Group.Enemies[Fight.Holder].IsAttacking());
	TestTrue(TEXT("The other waits"), Fight.Group.Enemies[Fight.Waiter].IsWaitingTurn());
	TestTrue(TEXT("And goes once the first is done"), Fight.WaiterGoes());
	TestFalse(TEXT("Which is no longer attacking"), Fight.Group.Enemies[Fight.Holder].IsAttacking());
	return true;
}

CENIZA_WORLD_TEST(FTurnsFreedByDeathTest, "CenizaYLuz.Logic.Tactics.Turns.FreedWhenTheHolderFalls")
{
	FOneTurn Fight;
	Fight.Group.Enemies[Fight.Holder].ReceiveHit(1, 500.0, FVector2D::ZeroVector, Fight.Group.Rng, 0, Fight.Group.Events);
	Fight.Group.Tick();
	TestTrue(TEXT("The other has the turn at once"), Fight.Group.Enemies[Fight.Waiter].HasAttackTurn());
	TestTrue(TEXT("And uses it"), Fight.WaiterGoes());
	return true;
}

CENIZA_WORLD_TEST(FTurnsFreedByStaggerTest, "CenizaYLuz.Logic.Tactics.Turns.FreedWhenTheHolderIsStaggered")
{
	FOneTurn Fight(CenizaTest::BruteParams());
	// The brute holds it if it won the draw; either way the holder is cut with a counter.
	Fight.Group.Enemies[Fight.Holder].ReceiveHit(1, 5.0, FVector2D::ZeroVector, Fight.Group.Rng, 0, Fight.Group.Events, true);
	TestTrue(TEXT("Staggered"), Fight.Group.Enemies[Fight.Holder].GetPhase() == EEnemyPhase::Stagger);
	Fight.Group.Tick();
	TestTrue(TEXT("The turn goes to the other"), Fight.Group.Enemies[Fight.Waiter].HasAttackTurn());
	return true;
}

CENIZA_WORLD_TEST(FTurnsFreedByInterestTest, "CenizaYLuz.Logic.Tactics.Turns.FreedWhenTheHolderLosesInterest")
{
	FOneTurn Fight(CenizaTest::ChargerParams(), true);
	// The holder is taken far away: it finishes its attack, loses the player and leaves the turn.
	Fight.Group.Enemies[Fight.Holder].SetPosition(FVector2D(6000.0, 0.0));
	TestTrue(TEXT("The other goes"), Fight.WaiterGoes());
	Fight.Group.Run(3.0);
	TestTrue(TEXT("The first is idle"), Fight.Group.Enemies[Fight.Holder].GetPhase() == EEnemyPhase::Idle);
	TestFalse(TEXT("With no turn"), Fight.Group.Enemies[Fight.Holder].HasAttackTurn());
	return true;
}

CENIZA_WORLD_TEST(FTurnsFreedByRemovalTest, "CenizaYLuz.Logic.Tactics.Turns.FreedWhenTheHolderIsGone")
{
	FOneTurn Fight;
	// Gone from the world (the zone let it go) while it still held the turn.
	Fight.Group.Removed[Fight.Holder] = true;
	Fight.Group.Tick();
	TestTrue(TEXT("Nothing is kept for it"), Fight.Group.Enemies[Fight.Waiter].HasAttackTurn());
	TestTrue(TEXT("The other attacks"), Fight.WaiterGoes());
	return true;
}

CENIZA_WORLD_TEST(FTurnsPlayerDownTest, "CenizaYLuz.Logic.Tactics.Turns.FreedWhileThePlayerIsDownAndBackAfterwards")
{
	FGroup Group;
	CenizaTest::AddRing(Group, CenizaTest::ChargerParams(), 4, 300.0);
	Group.Run(2.0);
	Group.Context.bPlayerAlive = false;
	Group.Run(3.0);
	TestEqual(TEXT("Nobody attacks"), Group.Attacker(), static_cast<int32>(INDEX_NONE));
	for (const FEnemy& Enemy : Group.Enemies)
	{
		TestFalse(TEXT("Nor keeps a turn"), Enemy.HasAttackTurn());
	}
	Group.Context.bPlayerAlive = true;
	const int32 Before = Group.Windups.Num();
	Group.Run(8.0);
	TestTrue(TEXT("They go on afterwards"), Group.Windups.Num() >= Before + 4);
	TestEqual(TEXT("Two at once again"), Group.MostAttackers, 2);
	return true;
}

CENIZA_WORLD_TEST(FTurnsSameSeedTest, "CenizaYLuz.Logic.Tactics.Turns.SameSeedSameFight")
{
	const auto Play = [](uint64 Seed)
	{
		FGroup Group(Seed);
		CenizaTest::AddRing(Group, CenizaTest::ChargerParams(), 3, 500.0);
		CenizaTest::AddRing(Group, CenizaTest::CirclerParams(), 2, 600.0, 0.5);
		Group.Add(CenizaTest::BruteParams(), FVector2D(0.0, 900.0));
		Group.Add(CenizaTest::ShooterParams(), FVector2D(-800.0, 0.0));
		Group.Run(30.0);
		return Group;
	};
	const FGroup First = Play(77);
	const FGroup Second = Play(77);
	TestTrue(TEXT("Something happened"), First.Windups.Num() > 10);
	TestTrue(TEXT("The same attacks at the same steps"), First.Windups == Second.Windups);
	for (int32 Index = 0; Index < First.Enemies.Num(); ++Index)
	{
		TestTrue(TEXT("And the same places"), First.Enemies[Index].GetPosition().Equals(Second.Enemies[Index].GetPosition(), 1e-9));
	}
	return true;
}

CENIZA_WORLD_TEST(FTurnsTieBySeedTest, "CenizaYLuz.Logic.Tactics.Turns.TiesAreSettledByTheSeedNotByTheOrder")
{
	bool bFirstWon = false;
	bool bSecondWon = false;
	for (uint64 Seed = 1; Seed <= 32; ++Seed)
	{
		FGroup Group(Seed);
		Group.Rules.Tactics.MaxAttackers = 1;
		Group.Add(CenizaTest::ChargerParams(), FVector2D(150.0, 0.0));
		Group.Add(CenizaTest::ChargerParams(), FVector2D(-150.0, 0.0));
		Group.Run(1.0);
		if (Group.Windups.Num() > 0)
		{
			bFirstWon |= Group.Windups[0].Key == 1;
			bSecondWon |= Group.Windups[0].Key == 2;
		}
	}
	TestTrue(TEXT("Either of them may be first"), bFirstWon && bSecondWon);
	return true;
}

CENIZA_WORLD_TEST(FTurnsWaitingMovesTest, "CenizaYLuz.Logic.Tactics.Turns.TheWaitingWalkRoundThePlayer")
{
	FGroup Group;
	Group.Rules.Tactics.MaxAttackers = 1;
	// The first keeps the only turn busy with a very long recovery; it is the second that is watched.
	FEnemyParams Slow = CenizaTest::ChargerParams();
	Slow.Recover = 10.0;
	const int32 Busy = Group.Add(Slow, FVector2D(150.0, 0.0));
	Group.Run(1.0);
	const int32 Waiter = Group.Add(CenizaTest::BruteParams(), FVector2D(-350.0, 0.0));
	Group.Run(0.9);
	double Walked = 0.0;
	double Swept = 0.0;
	int32 Waited = 0;
	for (int32 Step = 0; Step < 120; ++Step)
	{
		const FVector2D Before = Group.Enemies[Waiter].GetPosition();
		Group.Tick();
		const FVector2D After = Group.Enemies[Waiter].GetPosition();
		if (Group.Enemies[Waiter].IsWaitingTurn())
		{
			++Waited;
			Walked += FVector2D::Distance(Before, After);
			Swept += FMath::Abs(FMath::Atan2(FVector2D::CrossProduct(Before, After), FVector2D::DotProduct(Before, After)));
			TestEqual(TEXT("At its waiting distance"), After.Size(), 350.0, 40.0);
		}
	}
	TestTrue(TEXT("It did wait"), Waited > 40);
	TestTrue(TEXT("Walking, not standing"), Walked > Waited * 1.0);
	TestTrue(TEXT("Round the player"), Swept > 0.2);
	TestTrue(TEXT("The busy one did attack"), Group.CountWindups(Busy) >= 1);
	return true;
}

CENIZA_WORLD_TEST(FTurnsShooterSidestepsTest, "CenizaYLuz.Logic.Tactics.Turns.AShooterWithoutATurnSidesteps")
{
	CenizaTest::FEnemyRun Run(
		CenizaTest::ShooterParams(), FVector2D(800.0, 0.0), FVector2D::ZeroVector, false, 1, CenizaTest::TacticalRules());
	Run.FinishSpawn();
	Run.Enemy.SetAttackTurn(false);
	Run.Tick(60);
	TestTrue(TEXT("It does not fire"), Run.Shots == 0 && Run.Enemy.IsWaitingTurn());
	TestTrue(TEXT("It moves to the side"), FMath::Abs(Run.Position.Y) > 50.0);
	TestEqual(TEXT("At its distance"), Run.DistanceToPlayer(), 800.0, 20.0);
	Run.Enemy.SetAttackTurn(true);
	TestTrue(TEXT("With the turn it takes aim"), Run.TickUntil(EEnemyPhase::Windup, 5) >= 0);
	return true;
}

CENIZA_WORLD_TEST(FTurnsAloneTest, "CenizaYLuz.Logic.Tactics.Turns.AloneNothingChanges")
{
	FGroup Group;
	Group.Add(CenizaTest::ChargerParams(), FVector2D(900.0, 0.0));
	CenizaTest::FEnemyRun Alone(CenizaTest::ChargerParams(), FVector2D(900.0, 0.0), FVector2D::ZeroVector);
	for (int32 Step = 0; Step < 600; ++Step)
	{
		Group.Tick();
		Alone.Tick();
		if (Group.Enemies[0].GetPhase() != Alone.Enemy.GetPhase() || !Group.Enemies[0].GetPosition().Equals(Alone.Position, 1e-6))
		{
			AddError(FString::Printf(TEXT("They differ at step %d"), Step));
			return false;
		}
	}
	TestTrue(TEXT("It attacked"), Group.Windups.Num() > 0);
	return true;
}

CENIZA_WORLD_TEST(FTurnsReservationYieldsTest, "CenizaYLuz.Logic.Tactics.Turns.ATurnThatCannotBeUsedPassesOn")
{
	FGroup Group;
	Group.Rules.Tactics.MaxAttackers = 1;
	// Held where it is, out of its reach but close enough to ask: it would keep the turn for ever.
	const int32 Stuck = Group.Add(CenizaTest::ChargerParams(), FVector2D(300.0, 0.0));
	Group.Pinned[Stuck] = true;
	Group.Run(1.5);
	const int32 Other = Group.Add(CenizaTest::ChargerParams(), FVector2D(-300.0, 0.0));
	TestTrue(TEXT("The other gets to attack"), Group.RunUntilWindup(Other, 5.0));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
