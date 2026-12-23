#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	class FRng;

	/** Numbers of the loose sparks (Data/Balance.csv, group Spark). Distances in cm, speeds in cm/s, times in seconds. */
	struct FSparkParams
	{
		/** Closer than this a spark flies to the player. */
		double MagnetRadius = 0.0;
		double MagnetSpeed = 0.0;
		double PickupRadius = 0.0;
		/** A new spark cannot be pulled or picked up before this, so it is seen falling. */
		double SettleTime = 0.0;
		double Lifetime = 0.0;
		/** Speed it jumps out with. */
		double BurstSpeed = 0.0;
	};

	/** One spark on the ground plane. Its hop is only drawn, from Age. */
	struct FSpark
	{
		FVector2D Position = FVector2D::ZeroVector;
		FVector2D Velocity = FVector2D::ZeroVector;
		double Age = 0.0;
		int32 Value = 1;
	};

	/**
	 * The sparks enemies drop: they jump out, slow down, fly to the player when close and are picked up, or go out after
	 * their lifetime. Fixed capacity: no allocation after Reset (beyond it the value joins the newest spark).
	 */
	class CENIZALOGIC_API FSparkField
	{
	public:
		static constexpr int32 MaxSparks = 96;

		/** Removes every spark and reserves the capacity. */
		void Reset();

		/** Count sparks of one each, spread in a ring around From. */
		void Burst(const FVector2D& From, int32 Count, const FSparkParams& Params, FRng& Rng);

		/** One step. Returns the value picked up (nothing is picked up or pulled while bCanCollect is false). */
		int32 Advance(double Dt, const FVector2D& Player, bool bCanCollect, const FSparkParams& Params);

		TConstArrayView<FSpark> GetSparks() const { return Sparks; }

	private:
		TArray<FSpark> Sparks;
	};
} // namespace Ceniza
