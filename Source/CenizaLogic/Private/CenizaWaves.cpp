#include "CenizaWaves.h"

namespace Ceniza
{
	void FWaveRunner::Reset(const FArenaRules& InRules, TConstArrayView<FWaveGroup> InGroups)
	{
		Rules = InRules;
		Groups.Reset();
		WaveNumbers.Reset();
		for (const FWaveGroup& Group : InGroups)
		{
			if (Group.Wave > 0 && Group.Count > 0)
			{
				Groups.Add(Group);
				WaveNumbers.AddUnique(Group.Wave);
			}
		}
		WaveNumbers.Sort();
		WaveIndex = 0;
		Remaining = 0;
		LoopCount = 0;
		Timer = FMath::Max(Rules.FirstDelay, 0.0);
		// Without waves there is nothing to fight: the arena is complete from the start.
		Phase = WaveNumbers.IsEmpty() ? EWavePhase::Completed : EWavePhase::Waiting;
	}

	double FWaveRunner::GetHealthFactor() const
	{
		const double Factor = FMath::IsFinite(Rules.LoopHealthFactor) ? FMath::Max(Rules.LoopHealthFactor, 1.0) : 1.0;
		return FMath::Pow(Factor, static_cast<double>(LoopCount));
	}

	int32 FWaveRunner::GetWaveNumber() const
	{
		return WaveNumbers.IsValidIndex(WaveIndex) ? WaveNumbers[WaveIndex] : 0;
	}

	void FWaveRunner::NotifyEnemyDefeated()
	{
		if (Phase == EWavePhase::Fighting && Remaining > 0)
		{
			--Remaining;
		}
	}

	bool FWaveRunner::RetryCurrentWave()
	{
		if (Phase == EWavePhase::Completed)
		{
			return false;
		}
		Phase = EWavePhase::Waiting;
		Remaining = 0;
		Timer = FMath::Max(Rules.FirstDelay, 0.0);
		return true;
	}

	void FWaveRunner::Advance(
		double Dt, int32 SpawnPointCount, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events, TArray<FSpawnOrder>& OutOrders)
	{
		TArray<int32, TInlineAllocator<16>> All;
		for (int32 Index = 0; Index < SpawnPointCount; ++Index)
		{
			All.Add(Index);
		}
		AdvanceWith(Dt, All, Rng, StepIndex, Events, OutOrders);
	}

	void FWaveRunner::Advance(double Dt, TConstArrayView<FVector2D> SpawnPoints, const FVector2D& PlayerPos, FRng& Rng, int64 StepIndex,
		TArray<FLogicEvent>& Events, TArray<FSpawnOrder>& OutOrders)
	{
		// Not far enough from the player: skipped, unless that leaves nothing.
		TArray<int32, TInlineAllocator<16>> Eligible;
		const double MinDistance = FMath::Max(Rules.MinSpawnDistance, 0.0);
		for (int32 Index = 0; Index < SpawnPoints.Num(); ++Index)
		{
			if (FVector2D::Distance(SpawnPoints[Index], PlayerPos) >= MinDistance)
			{
				Eligible.Add(Index);
			}
		}
		if (Eligible.IsEmpty())
		{
			for (int32 Index = 0; Index < SpawnPoints.Num(); ++Index)
			{
				Eligible.Add(Index);
			}
		}
		AdvanceWith(Dt, Eligible, Rng, StepIndex, Events, OutOrders);
	}

	void FWaveRunner::AdvanceWith(
		double Dt, TConstArrayView<int32> Eligible, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events, TArray<FSpawnOrder>& OutOrders)
	{
		if (Phase == EWavePhase::Completed || !(Dt > 0.0) || !FMath::IsFinite(Dt))
		{
			return;
		}
		FLogicEvent Event;
		Event.Step = StepIndex;
		Event.Value = static_cast<float>(GetWaveNumber());

		if (Phase == EWavePhase::Fighting)
		{
			if (Remaining > 0)
			{
				return;
			}
			Event.Type = ELogicEventType::WaveCleared;
			Events.Add(Event);
			if (WaveIndex + 1 >= WaveNumbers.Num())
			{
				Event.Type = ELogicEventType::ArenaCompleted;
				Events.Add(Event);
				if (Rules.bLoop)
				{
					// Another lap: the first wave again, tougher.
					++LoopCount;
					WaveIndex = 0;
					Phase = EWavePhase::Waiting;
					Timer = FMath::Max(Rules.Intermission, 0.0);
				}
				else
				{
					Phase = EWavePhase::Completed;
				}
				return;
			}
			++WaveIndex;
			Phase = EWavePhase::Waiting;
			Timer = FMath::Max(Rules.Intermission, 0.0);
			return;
		}

		// Waiting: when the timer ends the wave appears.
		Timer -= Dt;
		if (Timer > 1e-9)
		{
			return;
		}
		const int32 WaveNumber = GetWaveNumber();
		TArray<int32, TInlineAllocator<16>> Points;
		Points.Append(Eligible.GetData(), Eligible.Num());
		for (int32 Index = Points.Num() - 1; Index > 0; --Index)
		{
			Points.Swap(Index, Rng.NextInt(0, Index));
		}
		const double Factor = GetHealthFactor();
		int32 Total = 0;
		for (const FWaveGroup& Group : Groups)
		{
			for (int32 Copy = 0; Group.Wave == WaveNumber && Copy < Group.Count; ++Copy)
			{
				FSpawnOrder Order;
				Order.Kind = Group.Kind;
				Order.PointIndex = Points.IsEmpty() ? 0 : Points[Total % Points.Num()];
				Order.HealthFactor = Factor;
				OutOrders.Add(Order);
				++Total;
			}
		}
		Remaining = Total;
		Phase = EWavePhase::Fighting;
		Event.Type = ELogicEventType::WaveStarted;
		Events.Add(Event);
	}
} // namespace Ceniza
