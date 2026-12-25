#include "CenizaAnimSelector.h"
#include "CenizaBlockedMotion.h"
#include "CenizaFixedStep.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr double BlockedRun = 600.0;
	constexpr double BlockedMin = 24.0;

	/** One frame of the game at 60 frames per second: what was asked and done, then the step and the pose it gives. */
	Ceniza::FAnimPose BlockedFrame(
		Ceniza::FBlockedMotion& Block, Ceniza::FAnimSelector& Selector, double Asked, double Moved, bool bAtRest = true)
	{
		const Ceniza::FAnimParams Params = CenizaTest::AnimParams();
		Block.Observe(Asked, Moved, BlockedMin);
		Block.Step(Ceniza::FixedStepSeconds, Params.BlendAction, bAtRest);
		Ceniza::FAnimInput Input;
		Input.Speed = Asked * Block.GetSpeedShare();
		return Selector.Step(Input, Params);
	}

	double BlockedWeight(const Ceniza::FAnimPose& Pose, Ceniza::EAnimClip Clip)
	{
		for (int32 Index = 0; Index < Pose.Count; ++Index)
		{
			if (Pose.Layers[Index].Clip == Clip)
			{
				return Pose.Layers[Index].Weight;
			}
		}
		return 0.0;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockedHeadOnTest, "CenizaYLuz.Logic.BlockedMotion.HeadOnStandsWithoutFlicker", CENIZA_LOGIC_TEST_FLAGS)
bool FBlockedHeadOnTest::RunTest(const FString& Parameters)
{
	Ceniza::FBlockedMotion Block;
	Ceniza::FAnimSelector Selector;
	for (int32 Step = 0; Step < 30; ++Step)
	{
		BlockedFrame(Block, Selector, BlockedRun, BlockedRun);
	}
	double Last = 1.0;
	for (int32 Step = 0; Step < 60; ++Step)
	{
		// The first frame still covered part of the way.
		const Ceniza::FAnimPose Pose = BlockedFrame(Block, Selector, BlockedRun, Step == 0 ? 200.0 : 0.0);
		TestTrue(TEXT("The speed shown only goes down"), Block.GetSpeedShare() <= Last + 1e-12);
		Last = Block.GetSpeedShare();
		if (Step >= 6)
		{
			TestEqual(TEXT("Standing, and it stays so"), BlockedWeight(Pose, Ceniza::EAnimClip::Idle), 1.0, 1e-9);
			TestEqual(TEXT("The Blade is down"), Block.GetLowered(), 1.0, 1e-9);
		}
	}
	// Letting go of the keys against the wall, and pushing again: the legs do not start for a moment.
	for (const double Asked : {300.0, 0.0, 0.0, 75.0})
	{
		BlockedFrame(Block, Selector, Asked, 0.0);
		TestEqual(TEXT("Still standing"), Block.GetSpeedShare(), 0.0, 1e-9);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockedDiagonalTest, "CenizaYLuz.Logic.BlockedMotion.DiagonalRunsSlower", CENIZA_LOGIC_TEST_FLAGS)
bool FBlockedDiagonalTest::RunTest(const FString& Parameters)
{
	Ceniza::FBlockedMotion Block;
	Ceniza::FAnimSelector Selector;
	const double Sliding = BlockedRun * UE_DOUBLE_SQRT_2 * 0.5;
	Ceniza::FAnimPose Pose;
	for (int32 Step = 0; Step < 30; ++Step)
	{
		Pose = BlockedFrame(Block, Selector, BlockedRun, Sliding);
	}
	TestEqual(TEXT("The legs go at the real speed"), Block.GetSpeedShare() * BlockedRun, Sliding, 1e-6);
	TestTrue(TEXT("Still running"), BlockedWeight(Pose, Ceniza::EAnimClip::Run) > 0.4);
	TestTrue(TEXT("Part walk"), BlockedWeight(Pose, Ceniza::EAnimClip::Walk) > 0.0);
	TestEqual(TEXT("No idle in it"), BlockedWeight(Pose, Ceniza::EAnimClip::Idle), 0.0, 1e-9);
	TestEqual(TEXT("The Blade goes down by what pushes into the wall"), Block.GetLowered(), UE_DOUBLE_SQRT_2 * 0.5, 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBlockedFreeTest, "CenizaYLuz.Logic.BlockedMotion.FreeIsUnchangedAndRecoversAtOnce", CENIZA_LOGIC_TEST_FLAGS)
bool FBlockedFreeTest::RunTest(const FString& Parameters)
{
	Ceniza::FBlockedMotion Block;
	Ceniza::FAnimSelector Selector;
	// Speeding up, running, a step up that eats a little: nothing changes.
	for (const double Asked : {75.0, 150.0, 450.0, BlockedRun, BlockedRun})
	{
		BlockedFrame(Block, Selector, Asked, Asked);
		TestEqual(TEXT("Whole speed"), Block.GetSpeedShare(), 1.0);
		BlockedFrame(Block, Selector, Asked, Asked * 0.97);
		TestEqual(TEXT("Whole speed over a small loss"), Block.GetSpeedShare(), 1.0);
		TestEqual(TEXT("Nothing lowered"), Block.GetLowered(), 0.0);
	}
	for (int32 Step = 0; Step < 20; ++Step)
	{
		BlockedFrame(Block, Selector, BlockedRun, 0.0);
	}
	BlockedFrame(Block, Selector, BlockedRun, BlockedRun);
	TestEqual(TEXT("Free again: the whole speed in the same step"), Block.GetSpeedShare(), 1.0);
	for (int32 Step = 0; Step < 6; ++Step)
	{
		BlockedFrame(Block, Selector, BlockedRun, BlockedRun);
	}
	TestEqual(TEXT("And the Blade is back"), Block.GetLowered(), 0.0, 1e-9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FBlockedActionsTest, "CenizaYLuz.Logic.BlockedMotion.ActionsKeepTheBladeAndBadInput", CENIZA_LOGIC_TEST_FLAGS)
bool FBlockedActionsTest::RunTest(const FString& Parameters)
{
	Ceniza::FBlockedMotion Block;
	Ceniza::FAnimSelector Selector;
	for (int32 Step = 0; Step < 20; ++Step)
	{
		BlockedFrame(Block, Selector, BlockedRun, 0.0);
	}
	for (int32 Step = 0; Step < 10; ++Step)
	{
		BlockedFrame(Block, Selector, BlockedRun, 0.0, false);
	}
	TestEqual(TEXT("A swing or a roll holds the Blade as its clip says"), Block.GetLowered(), 0.0, 1e-9);

	const double NotANumber = std::numeric_limits<double>::quiet_NaN();
	Block.Observe(NotANumber, 100.0, BlockedMin);
	Block.Observe(BlockedRun, NotANumber, BlockedMin);
	Block.Step(Ceniza::FixedStepSeconds, 0.08, true);
	TestEqual(TEXT("What is not a number changes nothing"), Block.GetSpeedShare(), 0.0, 1e-9);

	Block.Reset();
	TestEqual(TEXT("Reset is free"), Block.GetSpeedShare(), 1.0);
	Block.Observe(BlockedRun, 300.0, BlockedMin);
	Block.Step(Ceniza::FixedStepSeconds, 0.0, true);
	TestEqual(TEXT("Without a fade time it changes at once"), Block.GetSpeedShare(), 0.5, 1e-9);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
