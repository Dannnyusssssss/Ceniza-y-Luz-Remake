#pragma once

#include "CoreMinimal.h"

#include "CenizaLogicEvent.h"
#include "CenizaRng.h"

namespace Ceniza
{
	/** One row of Data/Waves.csv: Count enemies of the kind Kind (the Name of Data/Enemies.csv) in wave Wave (numbered from 1). */
	struct FWaveGroup
	{
		int32 Wave = 0;
		FName Kind;
		int32 Count = 0;
	};

	/** Numbers of the arena (Data/Balance.csv, group Arena). Seconds. */
	struct FArenaRules
	{
		/** Wait before the first wave, and after a retry. */
		double FirstDelay = 0.0;
		/** Wait between a cleared wave and the next one. */
		double Intermission = 0.0;
		/** After the last wave the arena starts over (the practice arena). False: it ends there (Completed). */
		bool bLoop = false;
		/** Each lap multiplies the health of the enemies by this, accumulating (lap 2 = once, lap 3 = twice...). At least 1. */
		double LoopHealthFactor = 1.0;
		/** Spawn points closer to the player than this (cm) are not used while there are others farther away. */
		double MinSpawnDistance = 0.0;
	};

	/** An enemy the game layer must create when a wave starts. */
	struct FSpawnOrder
	{
		FName Kind;
		/** Which spawn point to use, in [0, SpawnPointCount): shuffled so every enemy gets a different one while there are points. */
		int32 PointIndex = 0;
		/** Multiplier of the enemy's health for this lap of the arena (FEnemy::Spawn HealthFactor). */
		double HealthFactor = 1.0;
	};

	enum class EWavePhase : uint8
	{
		/** The wait before a wave (the timer counts down). */
		Waiting,
		/** A wave is on: some of its enemies are alive. */
		Fighting,
		/** The last wave was cleared. */
		Completed,
	};

	/**
	 * The waves of the arena: wait, spawn the wave, fight until every enemy of it is defeated, wait, next wave; after the
	 * last one the arena is completed. The wave counts defeats (NotifyEnemyDefeated) instead of looking at who is alive, so
	 * the game layer may create the enemies a step later. Time and rng are injected.
	 */
	class CENIZALOGIC_API FWaveRunner
	{
	public:
		/** Starts at the first wave, waiting FirstDelay. Groups with a non-positive wave or count are ignored; gaps in the numbers are
		 * skipped. */
		void Reset(const FArenaRules& InRules, TConstArrayView<FWaveGroup> InGroups);

		/**
		 * Advances Dt seconds. When the wait ends it appends the enemies of the wave to OutOrders (clear it before) and reports
		 * WaveStarted. When every enemy of the wave is defeated it reports WaveCleared, then waits Intermission, or reports
		 * ArenaCompleted after the last one (when the rules loop, the waves then start over after Intermission).
		 */
		void Advance(
			double Dt, int32 SpawnPointCount, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events, TArray<FSpawnOrder>& OutOrders);

		/**
		 * Same, knowing where the spawn points are and where the player stands: the points closer than MinSpawnDistance are left out
		 * (if every point is that close, all of them are used). PointIndex is the index in SpawnPoints.
		 */
		void Advance(double Dt, TConstArrayView<FVector2D> SpawnPoints, const FVector2D& PlayerPos, FRng& Rng, int64 StepIndex,
			TArray<FLogicEvent>& Events, TArray<FSpawnOrder>& OutOrders);

		/** One enemy of the wave was defeated. Ignored when no wave is on. */
		void NotifyEnemyDefeated();

		/**
		 * The player was defeated and retries: the current wave starts over after FirstDelay (the game layer removes the survivors).
		 * Waves already cleared stay cleared. False if the arena is already completed.
		 */
		bool RetryCurrentWave();

		EWavePhase GetPhase() const { return Phase; }

		bool IsCompleted() const { return Phase == EWavePhase::Completed; }

		/** Number of the current (or next) wave as in the data; 0 if there are none. */
		int32 GetWaveNumber() const;

		/** How many waves there are. */
		int32 GetWaveCount() const { return WaveNumbers.Num(); }

		/** Enemies of the current wave not yet defeated. */
		int32 GetRemaining() const { return Remaining; }

		double GetTimer() const { return Timer; }

		/** Laps of the arena finished so far (0 on the first one). */
		int32 GetLoopCount() const { return LoopCount; }

		/** Health multiplier of the current lap: LoopHealthFactor to the power of GetLoopCount(). */
		double GetHealthFactor() const;

	private:
		void AdvanceWith(double Dt, TConstArrayView<int32> Eligible, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events,
			TArray<FSpawnOrder>& OutOrders);

		FArenaRules Rules;
		TArray<FWaveGroup> Groups;
		/** The wave numbers present in the data, ascending. */
		TArray<int32> WaveNumbers;
		EWavePhase Phase = EWavePhase::Completed;
		int32 WaveIndex = 0;
		int32 Remaining = 0;
		int32 LoopCount = 0;
		double Timer = 0.0;
	};
} // namespace Ceniza
