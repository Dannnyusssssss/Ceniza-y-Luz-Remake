#include "CenizaFixedStep.h"
#include "CenizaTestFlags.h"
#include "CenizaWaves.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	FArenaRules LoopingRules()
	{
		FArenaRules R;
		R.FirstDelay = 1.0;
		R.Intermission = 2.0;
		R.bLoop = true;
		R.LoopHealthFactor = 1.3;
		R.MinSpawnDistance = 700.0;
		return R;
	}

	TArray<FWaveGroup> TwoWaves()
	{
		TArray<FWaveGroup> Groups;
		FWaveGroup A;
		A.Wave = 1;
		A.Kind = TEXT("Brumilla");
		A.Count = 2;
		Groups.Add(A);
		FWaveGroup B;
		B.Wave = 2;
		B.Kind = TEXT("Tirador");
		B.Count = 1;
		Groups.Add(B);
		return Groups;
	}

	struct FLoopRun
	{
		FWaveRunner Runner;
		FRng Rng;
		TArray<FLogicEvent> Events;
		TArray<FSpawnOrder> Orders;
		TArray<FVector2D> Points;
		FVector2D Player = FVector2D::ZeroVector;
		int64 StepIndex = 0;

		explicit FLoopRun(const FArenaRules& Rules, uint64 Seed = 3) : Rng(Seed)
		{
			Runner.Reset(Rules, TwoWaves());
			// Two points near the player, three far away.
			Points.Add(FVector2D(100.0, 0.0));
			Points.Add(FVector2D(0.0, -300.0));
			Points.Add(FVector2D(1000.0, 0.0));
			Points.Add(FVector2D(-1200.0, 400.0));
			Points.Add(FVector2D(0.0, 1500.0));
		}

		/** Ticks until a wave appears; false if it does not within the limit. */
		bool NextWave(int32 Max = 2000)
		{
			for (int32 Index = 0; Index < Max; ++Index)
			{
				Orders.Reset();
				Runner.Advance(FixedStepSeconds, Points, Player, Rng, ++StepIndex, Events, Orders);
				if (!Orders.IsEmpty())
				{
					return true;
				}
			}
			return false;
		}

		/** Defeats every enemy of the wave and ticks once so the runner notices. */
		void ClearWave()
		{
			for (int32 Index = Runner.GetRemaining(); Index > 0; --Index)
			{
				Runner.NotifyEnemyDefeated();
			}
			Orders.Reset();
			Runner.Advance(FixedStepSeconds, Points, Player, Rng, ++StepIndex, Events, Orders);
		}

		int32 Count(ELogicEventType Type) const
		{
			int32 N = 0;
			for (const FLogicEvent& Event : Events)
			{
				N += Event.Type == Type ? 1 : 0;
			}
			return N;
		}
	};
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWaveLoopTest, "CenizaYLuz.Logic.Waves.LoopsWithTougherEnemies", CENIZA_LOGIC_TEST_FLAGS)
bool FWaveLoopTest::RunTest(const FString& Parameters)
{
	FLoopRun Run(LoopingRules());
	TestTrue(TEXT("Wave 1 of lap 1"), Run.NextWave());
	TestEqual(TEXT("Lap 1: normal health"), Run.Orders[0].HealthFactor, 1.0);
	Run.ClearWave();
	TestTrue(TEXT("Wave 2 of lap 1"), Run.NextWave());
	TestEqual(TEXT("Still lap 1"), Run.Orders[0].HealthFactor, 1.0);
	Run.ClearWave();

	TestEqual(TEXT("The arena was completed"), Run.Count(ELogicEventType::ArenaCompleted), 1);
	TestFalse(TEXT("But it does not stop"), Run.Runner.IsCompleted());
	TestEqual(TEXT("A lap is done"), Run.Runner.GetLoopCount(), 1);
	TestEqual(TEXT("Back to the first wave"), Run.Runner.GetWaveNumber(), 1);

	TestTrue(TEXT("Wave 1 of lap 2"), Run.NextWave());
	TestEqual(TEXT("It is the first wave again (two enemies)"), Run.Orders.Num(), 2);
	TestEqual(TEXT("Health x1.3"), Run.Orders[0].HealthFactor, 1.3, 1e-9);
	Run.ClearWave();
	TestTrue(TEXT("Wave 2 of lap 2"), Run.NextWave());
	Run.ClearWave();
	TestTrue(TEXT("Wave 1 of lap 3"), Run.NextWave());
	TestEqual(TEXT("The factor accumulates by lap: 1.3 x 1.3"), Run.Orders[0].HealthFactor, 1.69, 1e-9);
	TestEqual(TEXT("Completed twice by now"), Run.Count(ELogicEventType::ArenaCompleted), 2);

	// Without the loop flag the arena ends, as before.
	FArenaRules Once = LoopingRules();
	Once.bLoop = false;
	FLoopRun End(Once);
	End.NextWave();
	End.ClearWave();
	End.NextWave();
	End.ClearWave();
	TestTrue(TEXT("No loop: completed"), End.Runner.IsCompleted());

	// A factor below 1 never makes the enemies weaker.
	FArenaRules Weak = LoopingRules();
	Weak.LoopHealthFactor = 0.5;
	FLoopRun Soft(Weak);
	Soft.NextWave();
	Soft.ClearWave();
	Soft.NextWave();
	Soft.ClearWave();
	Soft.NextWave();
	TestEqual(TEXT("At least 1"), Soft.Orders[0].HealthFactor, 1.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWaveSpawnDistanceTest, "CenizaYLuz.Logic.Waves.SpawnPointsFarFromPlayer", CENIZA_LOGIC_TEST_FLAGS)
bool FWaveSpawnDistanceTest::RunTest(const FString& Parameters)
{
	// Points 0 and 1 are closer than 700 cm: while there are others, they are never used (whatever the seed).
	for (uint64 Seed = 1; Seed <= 20; ++Seed)
	{
		FLoopRun Run(LoopingRules(), Seed);
		Run.NextWave();
		for (const FSpawnOrder& Order : Run.Orders)
		{
			TestTrue(TEXT("Only the far points"), Order.PointIndex >= 2 && Order.PointIndex <= 4);
		}
	}

	// The player moves: the points near it change.
	FLoopRun Moved(LoopingRules());
	Moved.Player = FVector2D(1000.0, 0.0);
	Moved.NextWave();
	for (const FSpawnOrder& Order : Moved.Orders)
	{
		TestTrue(TEXT("Not the point where the player is"), Order.PointIndex != 2);
	}

	// If every point is too close, all of them are used rather than none.
	FLoopRun Crowded(LoopingRules());
	Crowded.Points.Reset();
	Crowded.Points.Add(FVector2D(50.0, 0.0));
	Crowded.Points.Add(FVector2D(0.0, 90.0));
	Crowded.NextWave();
	TestEqual(TEXT("Still two enemies"), Crowded.Orders.Num(), 2);
	for (const FSpawnOrder& Order : Crowded.Orders)
	{
		TestTrue(TEXT("A valid point"), Order.PointIndex == 0 || Order.PointIndex == 1);
	}

	// Without a minimum distance every point is possible.
	FArenaRules Free = LoopingRules();
	Free.MinSpawnDistance = 0.0;
	FLoopRun Any(Free);
	Any.NextWave();
	TestEqual(TEXT("Two orders"), Any.Orders.Num(), 2);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
