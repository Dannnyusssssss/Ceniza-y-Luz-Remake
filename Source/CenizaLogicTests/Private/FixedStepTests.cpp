#include "CenizaFixedStep.h"
#include "CenizaTestFlags.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFixedStepExactFramesTest, "CenizaYLuz.Logic.FixedStep.ExactFrames", CENIZA_LOGIC_TEST_FLAGS)
bool FFixedStepExactFramesTest::RunTest(const FString& Parameters)
{
	FFixedStepper Stepper;
	int32 Total = 0;
	for (int32 Frame = 0; Frame < FixedStepHz; ++Frame)
	{
		const FFixedStepResult Result = Stepper.Advance(FixedStepSeconds);
		TestEqual(TEXT("One step per 60 Hz frame"), Result.Steps, 1);
		TestFalse(TEXT("Not clamped"), Result.bClamped);
		Total += Result.Steps;
	}
	TestEqual(TEXT("60 frames of 1/60 s are 60 steps"), Total, FixedStepHz);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFixedStepAnyRateTest, "CenizaYLuz.Logic.FixedStep.SameStepsAtAnyFrameRate", CENIZA_LOGIC_TEST_FLAGS)
bool FFixedStepAnyRateTest::RunTest(const FString& Parameters)
{
	// One simulated second at several frame rates always runs 60 steps.
	const int32 Rates[] = {30, 45, 60, 75, 120, 144, 240};
	for (const int32 Rate : Rates)
	{
		FFixedStepper Stepper;
		int32 Total = 0;
		for (int32 Frame = 0; Frame < Rate; ++Frame)
		{
			Total += Stepper.Advance(1.0 / Rate).Steps;
		}
		TestEqual(*FString::Printf(TEXT("Steps in one second at %d FPS"), Rate), Total, FixedStepHz);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFixedStepAlphaTest, "CenizaYLuz.Logic.FixedStep.Alpha", CENIZA_LOGIC_TEST_FLAGS)
bool FFixedStepAlphaTest::RunTest(const FString& Parameters)
{
	FFixedStepper Stepper;
	FFixedStepResult Result = Stepper.Advance(FixedStepSeconds * 0.5);
	TestEqual(TEXT("Half a step: no steps yet"), Result.Steps, 0);
	TestNearlyEqual(TEXT("Half a step: alpha 0.5"), Result.Alpha, 0.5, 1e-9);

	Result = Stepper.Advance(FixedStepSeconds * 0.75);
	TestEqual(TEXT("1.25 steps: one step"), Result.Steps, 1);
	TestNearlyEqual(TEXT("1.25 steps: alpha 0.25"), Result.Alpha, 0.25, 1e-9);

	Result = Stepper.Advance(FixedStepSeconds * 2.0);
	TestEqual(TEXT("2.25 steps: two steps"), Result.Steps, 2);
	TestTrue(TEXT("Alpha stays in [0, 1)"), Result.Alpha >= 0.0 && Result.Alpha < 1.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFixedStepClampTest, "CenizaYLuz.Logic.FixedStep.ClampsStepsPerFrame", CENIZA_LOGIC_TEST_FLAGS)
bool FFixedStepClampTest::RunTest(const FString& Parameters)
{
	FFixedStepper Stepper;
	FFixedStepResult Result = Stepper.Advance(1.0);
	TestEqual(TEXT("A one-second hitch runs at most the cap"), Result.Steps, MaxFixedStepsPerFrame);
	TestTrue(TEXT("The drop is reported"), Result.bClamped);
	TestTrue(TEXT("Alpha is a valid fraction"), Result.Alpha >= 0.0 && Result.Alpha < 1.0);

	// The excess time is dropped, not owed: the next normal frame is one step.
	Result = Stepper.Advance(FixedStepSeconds);
	TestEqual(TEXT("No spiral: next frame is normal"), Result.Steps, 1);
	TestFalse(TEXT("Next frame is not clamped"), Result.bClamped);

	// Exactly the cap is not a drop.
	Stepper.Reset();
	Result = Stepper.Advance(FixedStepSeconds * MaxFixedStepsPerFrame);
	TestEqual(TEXT("Exactly the cap"), Result.Steps, MaxFixedStepsPerFrame);
	TestFalse(TEXT("Exactly the cap is not clamped"), Result.bClamped);

	// Absurd deltas do not overflow anything.
	Stepper.Reset();
	Result = Stepper.Advance(1.0e300);
	TestEqual(TEXT("Huge delta is capped"), Result.Steps, MaxFixedStepsPerFrame);
	Result = Stepper.Advance(std::numeric_limits<double>::infinity());
	TestEqual(TEXT("Infinite delta is capped"), Result.Steps, MaxFixedStepsPerFrame);
	TestTrue(TEXT("Alpha still valid"), Result.Alpha >= 0.0 && Result.Alpha < 1.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFixedStepInvalidDeltaTest, "CenizaYLuz.Logic.FixedStep.InvalidDeltaAndReset", CENIZA_LOGIC_TEST_FLAGS)
bool FFixedStepInvalidDeltaTest::RunTest(const FString& Parameters)
{
	FFixedStepper Stepper;
	TestEqual(TEXT("Negative delta"), Stepper.Advance(-1.0).Steps, 0);
	TestEqual(TEXT("NaN delta"), Stepper.Advance(std::numeric_limits<double>::quiet_NaN()).Steps, 0);
	TestEqual(TEXT("Zero delta"), Stepper.Advance(0.0).Steps, 0);

	Stepper.Advance(FixedStepSeconds * 0.9);
	Stepper.Reset();
	const FFixedStepResult Result = Stepper.Advance(FixedStepSeconds * 0.5);
	TestEqual(TEXT("Reset drops pending time"), Result.Steps, 0);
	TestNearlyEqual(TEXT("Reset drops pending alpha"), Result.Alpha, 0.5, 1e-9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFixedStepDeterministicTest, "CenizaYLuz.Logic.FixedStep.Deterministic", CENIZA_LOGIC_TEST_FLAGS)
bool FFixedStepDeterministicTest::RunTest(const FString& Parameters)
{
	const double Deltas[] = {0.016, 0.033, 0.007, 0.250, 0.016, 0.001, 0.120};
	FFixedStepper A;
	FFixedStepper B;
	for (const double Delta : Deltas)
	{
		const FFixedStepResult RA = A.Advance(Delta);
		const FFixedStepResult RB = B.Advance(Delta);
		TestEqual(TEXT("Same steps"), RA.Steps, RB.Steps);
		TestEqual(TEXT("Same alpha"), RA.Alpha, RB.Alpha);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
