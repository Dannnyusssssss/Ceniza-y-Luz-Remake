#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** Logic updates per second. The logic always advances in steps of FixedStepSeconds, whatever the frame rate. */
	inline constexpr int32 FixedStepHz = 60;
	inline constexpr double FixedStepSeconds = 1.0 / FixedStepHz;

	/** Cap on steps run in one frame. Beyond it the extra time is dropped, so a slow frame cannot start a spiral of catch-up. */
	inline constexpr int32 MaxFixedStepsPerFrame = 5;

	/** Longest real delta taken into account in one call (seconds). Longer hitches count as this. */
	inline constexpr double MaxFixedStepDeltaSeconds = 1.0;

	struct FFixedStepResult
	{
		/** How many logic steps to run this frame (0..MaxFixedStepsPerFrame). */
		int32 Steps = 0;
		/** Fraction [0, 1) of a step already elapsed after the steps run: the render interpolates with it. */
		double Alpha = 0.0;
		/** True when time was dropped because the frame needed more than MaxFixedStepsPerFrame steps. */
		bool bClamped = false;
	};

	/**
	 * Fixed-step accumulator. Feed it the real frame delta; it returns how many 60 Hz steps to run and the
	 * interpolation alpha. Pure and deterministic: the same sequence of deltas gives the same result.
	 */
	class CENIZALOGIC_API FFixedStepper
	{
	public:
		/** Non-positive and non-numeric deltas count as zero. */
		FFixedStepResult Advance(double DeltaSeconds);

		/** Drops the time not yet consumed (after a load, a pause or a teleport). */
		void Reset();

	private:
		/** Pending time, measured in steps (1.0 = one full step). */
		double Pending = 0.0;
	};
} // namespace Ceniza
