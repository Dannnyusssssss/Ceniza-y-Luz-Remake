#include "CenizaAnimSelector.h"
#include "CenizaAnimSelectorTestSupport.h"
#include "CenizaFixedStep.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace CenizaAnimSelTest;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnimSelectorAirTest, "CenizaYLuz.Logic.Anim.AirEntryLoopAndBackToTheRun", CENIZA_LOGIC_TEST_FLAGS)
bool FAnimSelectorAirTest::RunTest(const FString& Parameters)
{
	using Ceniza::EAnimClip;
	const Ceniza::FAnimParams Params = CenizaTest::AnimParams();
	Ceniza::FAnimSelector Selector;
	Ceniza::FAnimInput Air;
	Air.bGrounded = false;
	double Previous = 0.0;
	bool bInside = true;
	int32 Wraps = 0;
	for (int32 Step = 0; Step < 120; ++Step)
	{
		const Ceniza::FAnimPose Pose = Selector.Step(Air, Params);
		const double Time = Pose.Layers[0].Time;
		bInside = bInside && Time < Params.AirLoopTo + 1e-9;
		if (Time < Previous)
		{
			++Wraps;
			bInside = bInside && Time >= Params.AirLoopFrom - 1e-9;
		}
		Previous = Time;
	}
	TestTrue(TEXT("A long fall stays between the entry and the end of the loop"), bInside);
	TestTrue(TEXT("It loops, never back through the entry"), Wraps >= 3);

	// Landing on the run: the cycle goes on from the half with the right leg forward.
	const Ceniza::FAnimPose Landed = Selector.Step(AnimSelMoving(Params.RunSpeed), Params);
	const Ceniza::FAnimLayer* Run = AnimSelFind(Landed, EAnimClip::Run);
	if (TestNotNull(TEXT("The run fades in"), Run))
	{
		const double Length = Params.ClipLength[static_cast<int32>(EAnimClip::Run)];
		TestEqual(TEXT("From half of its cycle"), Run->Time, Length * 0.5 + Ceniza::FixedStepSeconds, 1e-9);
	}

	// The Dash comes in faster than a fall.
	Ceniza::FAnimSelector Fast;
	AnimSelRun(Fast, AnimSelMoving(0.0), 5);
	Ceniza::FAnimInput Dashing;
	Dashing.bDashing = true;
	AnimSelRun(Fast, Dashing, 6);
	TestFalse(TEXT("In after the fade of an action"), Fast.IsFading());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnimSelectorPulseTest, "CenizaYLuz.Logic.Anim.PulseGestureOverTheTrunk", CENIZA_LOGIC_TEST_FLAGS)
bool FAnimSelectorPulseTest::RunTest(const FString& Parameters)
{
	using Ceniza::EAnimClip;
	const Ceniza::FAnimParams Params = CenizaTest::AnimParams();
	const double Length = Params.ClipLength[static_cast<int32>(EAnimClip::Pulse)];
	Ceniza::FAnimSelector Selector;
	Ceniza::FAnimInput Input = AnimSelMoving(Params.RunSpeed);
	TestFalse(TEXT("No shot, no gesture"), Selector.Step(Input, Params).bUpper);

	Input.PulseTime = 0.0;
	Ceniza::FAnimPose Pose = Selector.Step(Input, Params);
	TestTrue(TEXT("It starts with the shot"), Pose.bUpper && Pose.Upper.Clip == EAnimClip::Pulse && Pose.Upper.Time == 0.0);
	TestTrue(TEXT("Already more than half in"), Pose.Upper.Weight > 0.5);
	TestTrue(TEXT("The legs go on running"), Pose.Layers[0].Clip == EAnimClip::Run);
	Input.PulseTime = Length * 0.5;
	TestEqual(TEXT("Whole in the middle"), Selector.Step(Input, Params).Upper.Weight, 1.0, 1e-9);
	Input.PulseTime = Length - Params.PulseFadeOut * 0.5;
	TestEqual(TEXT("Going out at the end"), Selector.Step(Input, Params).Upper.Weight, 0.5, 1e-9);
	Input.PulseTime = Length;
	TestFalse(TEXT("Over"), Selector.Step(Input, Params).bUpper);

	// A swing begun after the shot takes the arms; one already under way does not.
	Input.PulseTime = 0.2;
	Input.bAttacking = true;
	Input.AttackTime = 0.05;
	TestFalse(TEXT("The new swing wins"), Selector.Step(Input, Params).bUpper);
	Input.AttackTime = 0.3;
	TestTrue(TEXT("A shot during a swing is seen"), Selector.Step(Input, Params).bUpper);
	Input.bHurt = true;
	TestFalse(TEXT("A blow ends it"), Selector.Step(Input, Params).bUpper);

	// Over the pose of the Dash the hand would end up by the knee: the Dash drops the gesture, and it stays dropped.
	Input.bHurt = false;
	Input.bAttacking = false;
	Input.PulseTime = 0.0;
	TestTrue(TEXT("A new shot"), Selector.Step(Input, Params).bUpper);
	Input.PulseTime = 0.1;
	Input.bDashing = true;
	TestFalse(TEXT("Not over the Dash"), Selector.Step(Input, Params).bUpper);
	Input.PulseTime = 0.3;
	Input.bDashing = false;
	TestFalse(TEXT("Nor half done after it"), Selector.Step(Input, Params).bUpper);
	Input.PulseTime = 0.0;
	TestTrue(TEXT("The next shot is seen again"), Selector.Step(Input, Params).bUpper);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
