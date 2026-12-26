#pragma once

#include "CenizaAnimSelector.h"
#include "CenizaTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

/** Shared by the test files of the animation selector. */
namespace CenizaAnimSelTest
{
	inline const Ceniza::FAnimLayer* AnimSelFind(const Ceniza::FAnimPose& Pose, Ceniza::EAnimClip Clip)
	{
		for (int32 Index = 0; Index < Pose.Count; ++Index)
		{
			if (Pose.Layers[Index].Clip == Clip)
			{
				return &Pose.Layers[Index];
			}
		}
		return nullptr;
	}

	/** Runs Steps fixed steps with the same input; returns the last pose. */
	inline Ceniza::FAnimPose AnimSelRun(Ceniza::FAnimSelector& Selector, const Ceniza::FAnimInput& Input, int32 Steps)
	{
		const Ceniza::FAnimParams Params = CenizaTest::AnimParams();
		Ceniza::FAnimPose Pose;
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			Pose = Selector.Step(Input, Params);
		}
		return Pose;
	}

	inline Ceniza::FAnimInput AnimSelMoving(double Speed)
	{
		Ceniza::FAnimInput Input;
		Input.Speed = Speed;
		return Input;
	}
} // namespace CenizaAnimSelTest

#endif // WITH_DEV_AUTOMATION_TESTS
