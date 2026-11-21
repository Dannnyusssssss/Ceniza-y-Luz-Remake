#include "CenizaCombatTestSupport.h"
#include "CenizaFixedStep.h"
#include "CenizaTestFlags.h"
#include "CenizaWaves.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	FArenaRules ArenaRules()
	{
		FArenaRules R;
		R.FirstDelay = 2.5;
		R.Intermission = 4.0;
		return R;
	}

	FWaveGroup Group(int32 Wave, const TCHAR* Kind, int32 Count)
	{
		FWaveGroup G;
		G.Wave = Wave;
		G.Kind = FName(Kind);
		G.Count = Count;
		return G;
	}

	TArray<FWaveGroup> ThreeWaves()
	{
		TArray<FWaveGroup> Groups;
		Groups.Add(Group(1, TEXT("Brumilla"), 3));
		Groups.Add(Group(2, TEXT("Brumilla"), 2));
		Groups.Add(Group(2, TEXT("Tirador"), 1));
		Groups.Add(Group(3, TEXT("Coloso"), 1));
		return Groups;
	}

	/** A runner plus what the game layer keeps while it runs. */
	struct FArenaRun
	{
		FWaveRunner Runner;
		FRng Rng;
		TArray<FLogicEvent> Events;
		TArray<FSpawnOrder> Orders;
		int64 StepIndex = 0;
		int32 Points = 5;

		explicit FArenaRun(const TArray<FWaveGroup>& Groups, uint64 Seed = 1) : Rng(Seed) { Runner.Reset(ArenaRules(), Groups); }

		void Tick()
		{
			Orders.Reset();
			Runner.Advance(FixedStepSeconds, Points, Rng, ++StepIndex, Events, Orders);
		}

		/** Ticks until orders appear (the wave starts) and returns the steps taken, or -1. */
		int32 TickUntilOrders(int32 Max = 2000)
		{
			for (int32 Index = 1; Index <= Max; ++Index)
			{
				Tick();
				if (!Orders.IsEmpty())
				{
					return Index;
				}
			}
			return -1;
		}

		int32 Count(ELogicEventType Type) const { return CenizaTest::CountEventsOf(Events, Type); }

		void Defeat(int32 Count)
		{
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Runner.NotifyEnemyDefeated();
			}
		}
	};
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWaveStartTest, "CenizaYLuz.Logic.Waves.StartAfterFirstDelay", CENIZA_LOGIC_TEST_FLAGS)
bool FWaveStartTest::RunTest(const FString& Parameters)
{
	FArenaRun Run(ThreeWaves());
	TestEqual(TEXT("Waiting"), Run.Runner.GetPhase(), EWavePhase::Waiting);
	TestEqual(TEXT("Three waves"), Run.Runner.GetWaveCount(), 3);
	TestEqual(TEXT("The first is number 1"), Run.Runner.GetWaveNumber(), 1);

	const int32 Steps = Run.TickUntilOrders();
	TestEqual(TEXT("The first wave appears after FirstDelay (2.5 s)"), Steps, CenizaTest::StepsFor(2.5));
	TestEqual(TEXT("Fighting"), Run.Runner.GetPhase(), EWavePhase::Fighting);
	TestEqual(TEXT("Three enemies"), Run.Orders.Num(), 3);
	for (const FSpawnOrder& Order : Run.Orders)
	{
		TestEqual(TEXT("Brumillas"), Order.Kind, FName(TEXT("Brumilla")));
	}
	TestEqual(TEXT("Three still to defeat"), Run.Runner.GetRemaining(), 3);
	TestEqual(TEXT("WaveStarted reported once"), Run.Count(ELogicEventType::WaveStarted), 1);
	TestEqual(TEXT("With the wave number"), Run.Events[0].Value, 1.0f);

	// Nothing more appears while the wave is on.
	for (int32 Index = 0; Index < 300; ++Index)
	{
		Run.Tick();
		TestEqual(TEXT("No new orders during the fight"), Run.Orders.Num(), 0);
	}
	TestEqual(TEXT("Still fighting"), Run.Runner.GetPhase(), EWavePhase::Fighting);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWaveClearTest, "CenizaYLuz.Logic.Waves.ClearAndIntermission", CENIZA_LOGIC_TEST_FLAGS)
bool FWaveClearTest::RunTest(const FString& Parameters)
{
	FArenaRun Run(ThreeWaves());
	Run.TickUntilOrders();
	Run.Defeat(2);
	Run.Tick();
	TestEqual(TEXT("Two of three defeated: the wave goes on"), Run.Runner.GetPhase(), EWavePhase::Fighting);
	TestEqual(TEXT("One left"), Run.Runner.GetRemaining(), 1);
	TestEqual(TEXT("Not cleared"), Run.Count(ELogicEventType::WaveCleared), 0);

	Run.Defeat(1);
	TestEqual(TEXT("Defeating is just a notice: the runner reacts on its next step"), Run.Count(ELogicEventType::WaveCleared), 0);
	Run.Tick();
	TestEqual(TEXT("Wave cleared"), Run.Count(ELogicEventType::WaveCleared), 1);
	TestEqual(TEXT("With its number"), Run.Events.Last().Value, 1.0f);
	TestEqual(TEXT("Waiting for the next one"), Run.Runner.GetPhase(), EWavePhase::Waiting);
	TestEqual(TEXT("It is wave 2"), Run.Runner.GetWaveNumber(), 2);
	TestEqual(TEXT("Not completed"), Run.Count(ELogicEventType::ArenaCompleted), 0);

	const int32 Steps = Run.TickUntilOrders();
	TestEqual(TEXT("The next wave comes after the intermission (4 s)"), Steps, CenizaTest::StepsFor(4.0));
	TestEqual(TEXT("Wave 2 has 2 Brumillas and a Tirador"), Run.Orders.Num(), 3);
	int32 Brumillas = 0;
	int32 Tiradors = 0;
	for (const FSpawnOrder& Order : Run.Orders)
	{
		Brumillas += Order.Kind == FName(TEXT("Brumilla")) ? 1 : 0;
		Tiradors += Order.Kind == FName(TEXT("Tirador")) ? 1 : 0;
	}
	TestEqual(TEXT("Two Brumillas"), Brumillas, 2);
	TestEqual(TEXT("One Tirador"), Tiradors, 1);
	TestEqual(TEXT("The event carries wave 2"), Run.Events.Last().Value, 2.0f);

	// A defeat notice when no wave is on does nothing.
	FArenaRun Idle(ThreeWaves());
	Idle.Defeat(5);
	TestEqual(TEXT("No wave on: notices are ignored"), Idle.Runner.GetRemaining(), 0);
	Idle.TickUntilOrders();
	TestEqual(TEXT("The wave still has all its enemies"), Idle.Runner.GetRemaining(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWaveCompleteTest, "CenizaYLuz.Logic.Waves.ArenaCompleted", CENIZA_LOGIC_TEST_FLAGS)
bool FWaveCompleteTest::RunTest(const FString& Parameters)
{
	FArenaRun Run(ThreeWaves());
	const int32 Sizes[3] = {3, 3, 1};
	for (int32 Wave = 0; Wave < 3; ++Wave)
	{
		TestTrue(TEXT("The wave appears"), Run.TickUntilOrders() > 0);
		TestEqual(TEXT("With its enemies"), Run.Orders.Num(), Sizes[Wave]);
		Run.Defeat(Sizes[Wave]);
		Run.Tick();
	}
	TestTrue(TEXT("Completed"), Run.Runner.IsCompleted());
	TestEqual(TEXT("Three waves cleared"), Run.Count(ELogicEventType::WaveCleared), 3);
	TestEqual(TEXT("The arena was completed once"), Run.Count(ELogicEventType::ArenaCompleted), 1);
	TestEqual(TEXT("After the last wave cleared"), Run.Events.Last().Type, ELogicEventType::ArenaCompleted);

	const int32 EventsBefore = Run.Events.Num();
	for (int32 Index = 0; Index < 600; ++Index)
	{
		Run.Tick();
		TestEqual(TEXT("Nothing more appears"), Run.Orders.Num(), 0);
	}
	TestEqual(TEXT("And nothing more is reported"), Run.Events.Num(), EventsBefore);
	TestFalse(TEXT("There is nothing to retry"), Run.Runner.RetryCurrentWave());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWaveRetryTest, "CenizaYLuz.Logic.Waves.RetryCurrentWave", CENIZA_LOGIC_TEST_FLAGS)
bool FWaveRetryTest::RunTest(const FString& Parameters)
{
	FArenaRun Run(ThreeWaves());
	Run.TickUntilOrders();
	Run.Defeat(3);
	Run.Tick();
	Run.TickUntilOrders();
	TestEqual(TEXT("Fighting wave 2"), Run.Runner.GetWaveNumber(), 2);
	Run.Defeat(1);
	TestEqual(TEXT("Two left"), Run.Runner.GetRemaining(), 2);

	// The player falls and retries: wave 2 starts over, wave 1 stays cleared.
	TestTrue(TEXT("Retry accepted"), Run.Runner.RetryCurrentWave());
	TestEqual(TEXT("Waiting again"), Run.Runner.GetPhase(), EWavePhase::Waiting);
	TestEqual(TEXT("Still wave 2"), Run.Runner.GetWaveNumber(), 2);
	TestEqual(TEXT("Nothing left over"), Run.Runner.GetRemaining(), 0);
	const int32 Steps = Run.TickUntilOrders();
	TestEqual(TEXT("After the short first delay (2.5 s), not the intermission"), Steps, CenizaTest::StepsFor(2.5));
	TestEqual(TEXT("Wave 2 with all its enemies again"), Run.Orders.Num(), 3);
	TestEqual(TEXT("Counted from the start"), Run.Runner.GetRemaining(), 3);
	TestEqual(TEXT("It started twice in all"), Run.Count(ELogicEventType::WaveStarted), 3);
	TestEqual(TEXT("Wave 1 was cleared once"), Run.Count(ELogicEventType::WaveCleared), 1);

	// Defeats made before the retry do not count for the new attempt.
	Run.Defeat(3);
	Run.Tick();
	TestEqual(TEXT("Cleared after the three new defeats"), Run.Count(ELogicEventType::WaveCleared), 2);

	// Retrying while waiting between waves restarts the wait with the first delay.
	FArenaRun Between(ThreeWaves());
	Between.TickUntilOrders();
	Between.Defeat(3);
	Between.Tick();
	Between.Tick(); // Intermission under way (the timer has started).
	for (int32 Index = 0; Index < 60; ++Index)
	{
		Between.Tick();
	}
	TestTrue(TEXT("Retry while waiting"), Between.Runner.RetryCurrentWave());
	TestEqual(TEXT("The wait starts over at FirstDelay"), Between.Runner.GetTimer(), 2.5, 1e-9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWaveSpawnPointsTest, "CenizaYLuz.Logic.Waves.SpawnPoints", CENIZA_LOGIC_TEST_FLAGS)
bool FWaveSpawnPointsTest::RunTest(const FString& Parameters)
{
	// 5 points, 3 enemies: three different points, all valid.
	FArenaRun Run(ThreeWaves(), 9);
	Run.TickUntilOrders();
	TSet<int32> Used;
	for (const FSpawnOrder& Order : Run.Orders)
	{
		TestTrue(TEXT("A valid point"), Order.PointIndex >= 0 && Order.PointIndex < 5);
		Used.Add(Order.PointIndex);
	}
	TestEqual(TEXT("Different points for different enemies"), Used.Num(), 3);

	// The same seed gives the same plan.
	FArenaRun Again(ThreeWaves(), 9);
	Again.TickUntilOrders();
	for (int32 Index = 0; Index < Run.Orders.Num(); ++Index)
	{
		TestEqual(TEXT("Same seed, same point"), Again.Orders[Index].PointIndex, Run.Orders[Index].PointIndex);
	}

	// More enemies than points: points are reused but stay valid.
	FArenaRun Few(ThreeWaves(), 3);
	Few.Points = 2;
	Few.TickUntilOrders();
	for (const FSpawnOrder& Order : Few.Orders)
	{
		TestTrue(TEXT("A valid point when there are fewer points"), Order.PointIndex >= 0 && Order.PointIndex < 2);
	}
	// Without points the index is 0 (the game layer decides).
	FArenaRun None(ThreeWaves(), 3);
	None.Points = 0;
	None.TickUntilOrders();
	TestEqual(TEXT("No points: still three orders"), None.Orders.Num(), 3);
	TestEqual(TEXT("Index 0"), None.Orders[0].PointIndex, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWaveDataEdgeTest, "CenizaYLuz.Logic.Waves.DataEdgeCases", CENIZA_LOGIC_TEST_FLAGS)
bool FWaveDataEdgeTest::RunTest(const FString& Parameters)
{
	// Invalid rows are ignored and gaps in the numbering are skipped.
	TArray<FWaveGroup> Groups;
	Groups.Add(Group(3, TEXT("Coloso"), 1));
	Groups.Add(Group(1, TEXT("Brumilla"), 2));
	Groups.Add(Group(0, TEXT("Brumilla"), 9));
	Groups.Add(Group(2, TEXT("Tirador"), 0));
	Groups.Add(Group(-1, TEXT("Tirador"), 4));
	FArenaRun Run(Groups);
	TestEqual(TEXT("Two valid waves: 1 and 3"), Run.Runner.GetWaveCount(), 2);
	Run.TickUntilOrders();
	TestEqual(TEXT("Wave 1 first even if it came second in the file"), Run.Orders.Num(), 2);
	Run.Defeat(2);
	Run.Tick();
	TestEqual(TEXT("Then wave 3"), Run.Runner.GetWaveNumber(), 3);

	const TArray<FWaveGroup> NoGroups;
	FArenaRun Empty(NoGroups);
	TestTrue(TEXT("No waves: the arena is complete from the start"), Empty.Runner.IsCompleted());
	Empty.Tick();
	TestEqual(TEXT("And it spawns nothing"), Empty.Orders.Num(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
