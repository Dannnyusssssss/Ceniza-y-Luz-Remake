#include "CenizaSparks.h"

#include "CenizaRng.h"

namespace Ceniza
{
	namespace
	{
		/** How fast a loose spark brakes (per second, exponential). */
		constexpr double SparkDrag = 3.0;
		/** The pull grows as the spark closes in: MagnetSpeed times (this - distance / radius). */
		constexpr double SparkPullBase = 1.4;
		/** Random share of the ring angle (radians) and of the burst speed. */
		constexpr double SparkAngleJitter = 0.4;
		constexpr double SparkMinSpeedShare = 0.6;
		constexpr double SparkSpeedShareRange = 0.6;
	} // namespace

	void FSparkField::Reset()
	{
		Sparks.Reset();
		Sparks.Reserve(MaxSparks);
	}

	void FSparkField::Burst(const FVector2D& From, int32 Count, const FSparkParams& Params, FRng& Rng)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (Sparks.Num() >= MaxSparks)
			{
				Sparks.Last().Value += Count - Index;
				return;
			}
			const double Angle = (static_cast<double>(Index) / Count) * UE_DOUBLE_TWO_PI + (Rng.NextFloat() * 2.0 - 1.0) * SparkAngleJitter;
			const double Speed = Params.BurstSpeed * (SparkMinSpeedShare + Rng.NextFloat() * SparkSpeedShareRange);
			FSpark Spark;
			Spark.Position = From;
			Spark.Velocity = FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Speed;
			Sparks.Add(Spark);
		}
	}

	int32 FSparkField::Advance(double Dt, const FVector2D& Player, bool bCanCollect, const FSparkParams& Params)
	{
		int32 Collected = 0;
		for (int32 Index = Sparks.Num() - 1; Index >= 0; --Index)
		{
			FSpark& Spark = Sparks[Index];
			Spark.Age += Dt;
			if (Spark.Age >= Params.Lifetime)
			{
				Sparks.RemoveAtSwap(Index, 1, EAllowShrinking::No);
				continue;
			}
			const bool bSettled = bCanCollect && Spark.Age >= Params.SettleTime;
			const FVector2D ToPlayer = Player - Spark.Position;
			const double Distance = ToPlayer.Size();
			const bool bPulled = bSettled && Params.MagnetRadius > 0.0 && Distance <= Params.MagnetRadius;
			if (bPulled)
			{
				const double Pull = Params.MagnetSpeed * (SparkPullBase - Distance / Params.MagnetRadius);
				// Never past the player in one step.
				const double Speed = Dt > 0.0 ? FMath::Min(Pull, Distance / Dt) : Pull;
				Spark.Velocity = Distance > UE_DOUBLE_KINDA_SMALL_NUMBER ? ToPlayer / Distance * Speed : FVector2D::ZeroVector;
			}
			else
			{
				Spark.Velocity *= FMath::Exp(-SparkDrag * Dt);
			}
			Spark.Position += Spark.Velocity * Dt;
			if (bSettled && FVector2D::Distance(Spark.Position, Player) <= Params.PickupRadius)
			{
				Collected += Spark.Value;
				Sparks.RemoveAtSwap(Index, 1, EAllowShrinking::No);
			}
		}
		return Collected;
	}
} // namespace Ceniza
