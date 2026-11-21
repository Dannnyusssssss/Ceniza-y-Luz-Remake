#include "CenizaFixedStep.h"

namespace Ceniza
{
	namespace
	{
		/** Absorbs floating-point error so that 60 frames of 1/60 s give exactly 60 steps. */
		constexpr double StepEpsilon = 1e-9;
	} // namespace

	FFixedStepResult FFixedStepper::Advance(double DeltaSeconds)
	{
		// The negated comparison also rejects NaN.
		const double Delta = !(DeltaSeconds > 0.0) ? 0.0 : FMath::Min(DeltaSeconds, MaxFixedStepDeltaSeconds);
		Pending += Delta * FixedStepHz;

		const double Whole = FMath::FloorToDouble(Pending + StepEpsilon);
		FFixedStepResult Result;
		Result.bClamped = Whole > MaxFixedStepsPerFrame;
		Result.Steps = Result.bClamped ? MaxFixedStepsPerFrame : static_cast<int32>(Whole);

		// Only the fraction survives: consumed steps and dropped steps both leave the accumulator.
		Pending = FMath::Max(0.0, Pending - Whole);
		Result.Alpha = FMath::Min(Pending, 1.0);
		return Result;
	}

	void FFixedStepper::Reset()
	{
		Pending = 0.0;
	}
} // namespace Ceniza
