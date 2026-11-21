#include "CenizaAnimSelector.h"
#include "CenizaFixedStep.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr double AnimSelTolerance = 1e-9;

	double AnimSelWeightSum(const Ceniza::FAnimPose& Pose)
	{
		double Sum = 0.0;
		for (int32 Index = 0; Index < Pose.Count; ++Index)
		{
			Sum += Pose.Layers[Index].Weight;
		}
		return Sum;
	}

	const Ceniza::FAnimLayer* AnimSelFind(const Ceniza::FAnimPose& Pose, Ceniza::EAnimClip Clip)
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

	double AnimSelWeightOf(const Ceniza::FAnimPose& Pose, Ceniza::EAnimClip Clip)
	{
		const Ceniza::FAnimLayer* Layer = AnimSelFind(Pose, Clip);
		return Layer ? Layer->Weight : 0.0;
	}

	/** Runs Steps fixed steps with the same input; returns the last pose. */
	Ceniza::FAnimPose AnimSelRun(Ceniza::FAnimSelector& Selector, const Ceniza::FAnimInput& Input, int32 Steps)
	{
		const Ceniza::FAnimParams Params = CenizaTest::AnimParams();
		Ceniza::FAnimPose Pose;
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			Pose = Selector.Step(Input, Params);
		}
		return Pose;
	}

	Ceniza::FAnimInput AnimSelMoving(double Speed)
	{
		Ceniza::FAnimInput Input;
		Input.Speed = Speed;
		return Input;
	}

	/** True if the pose is well formed: 1 or 2 layers, weights in [0, 1] adding up to 1, finite times. */
	bool AnimSelWellFormed(const Ceniza::FAnimPose& Pose)
	{
		if (Pose.Count < 1 || Pose.Count > Ceniza::MaxAnimLayers)
		{
			return false;
		}
		for (int32 Index = 0; Index < Pose.Count; ++Index)
		{
			const Ceniza::FAnimLayer& Layer = Pose.Layers[Index];
			if (!(Layer.Weight >= 0.0 && Layer.Weight <= 1.0) || !FMath::IsFinite(Layer.Time) || Layer.Time < 0.0)
			{
				return false;
			}
		}
		return FMath::Abs(AnimSelWeightSum(Pose) - 1.0) < AnimSelTolerance;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnimSelectorLocomotionMixTest, "CenizaYLuz.Logic.Anim.LocomotionMix", CENIZA_LOGIC_TEST_FLAGS)
bool FAnimSelectorLocomotionMixTest::RunTest(const FString& Parameters)
{
	using Ceniza::EAnimClip;
	const Ceniza::FAnimParams Params = CenizaTest::AnimParams();
	const double Still = Ceniza::IdleSpeedFraction * Params.WalkSpeed;

	{
		Ceniza::FAnimSelector Selector;
		const Ceniza::FAnimPose Pose = AnimSelRun(Selector, AnimSelMoving(0.0), 5);
		TestEqual(TEXT("Standing still plays one clip"), Pose.Count, 1);
		TestTrue(TEXT("It is the idle"), Pose.Layers[0].Clip == EAnimClip::Idle);
		TestTrue(TEXT("It loops"), Pose.Layers[0].bLooping);
		TestEqual(TEXT("At full weight"), Pose.Layers[0].Weight, 1.0, AnimSelTolerance);
	}
	{
		Ceniza::FAnimSelector Selector;
		const Ceniza::FAnimPose Pose = AnimSelRun(Selector, AnimSelMoving(Still * 0.9), 5);
		TestEqual(TEXT("Under the standing-still speed it is idle alone"), Pose.Count, 1);
		TestTrue(TEXT("Idle"), Pose.Layers[0].Clip == EAnimClip::Idle);
	}
	{
		Ceniza::FAnimSelector Selector;
		const double Middle = 0.5 * (Still + Params.WalkSpeed);
		const Ceniza::FAnimPose Pose = AnimSelRun(Selector, AnimSelMoving(Middle), 5);
		TestEqual(TEXT("Between idle and walk two clips play"), Pose.Count, 2);
		TestEqual(TEXT("Half idle"), AnimSelWeightOf(Pose, EAnimClip::Idle), 0.5, AnimSelTolerance);
		TestEqual(TEXT("Half walk"), AnimSelWeightOf(Pose, EAnimClip::Walk), 0.5, AnimSelTolerance);
	}
	{
		Ceniza::FAnimSelector Selector;
		const Ceniza::FAnimPose Pose = AnimSelRun(Selector, AnimSelMoving(Params.WalkSpeed), 5);
		TestEqual(TEXT("At the walking speed only walk plays"), Pose.Count, 1);
		TestTrue(TEXT("Walk"), Pose.Layers[0].Clip == EAnimClip::Walk);
	}
	{
		Ceniza::FAnimSelector Selector;
		const Ceniza::FAnimPose Pose = AnimSelRun(Selector, AnimSelMoving(0.5 * (Params.WalkSpeed + Params.RunSpeed)), 5);
		TestEqual(TEXT("Between walk and run two clips play"), Pose.Count, 2);
		TestEqual(TEXT("Half walk"), AnimSelWeightOf(Pose, EAnimClip::Walk), 0.5, AnimSelTolerance);
		TestEqual(TEXT("Half run"), AnimSelWeightOf(Pose, EAnimClip::Run), 0.5, AnimSelTolerance);
	}
	{
		Ceniza::FAnimSelector Selector;
		const Ceniza::FAnimPose Pose = AnimSelRun(Selector, AnimSelMoving(Params.RunSpeed * 3.0), 5);
		TestEqual(TEXT("Faster than running is run alone"), Pose.Count, 1);
		TestTrue(TEXT("Run"), Pose.Layers[0].Clip == EAnimClip::Run);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnimSelectorGaitSyncTest, "CenizaYLuz.Logic.Anim.WalkRunSync", CENIZA_LOGIC_TEST_FLAGS)
bool FAnimSelectorGaitSyncTest::RunTest(const FString& Parameters)
{
	using Ceniza::EAnimClip;
	const Ceniza::FAnimParams Params = CenizaTest::AnimParams();
	const double WalkLength = Params.ClipLength[static_cast<int32>(EAnimClip::Walk)];
	const double RunLength = Params.ClipLength[static_cast<int32>(EAnimClip::Run)];

	Ceniza::FAnimSelector Selector;
	// Speed climbs from walking to running and back; the feet must stay in step the whole way.
	bool bAlwaysInStep = true;
	bool bPhaseNeverJumps = true;
	bool bSawBoth = false;
	double PreviousPhase = -1.0;
	for (int32 Step = 0; Step < 600; ++Step)
	{
		const double Wave = 0.5 + 0.5 * FMath::Sin(Step * 0.05);
		const Ceniza::FAnimPose Pose = Selector.Step(AnimSelMoving(Params.WalkSpeed + Wave * (Params.RunSpeed - Params.WalkSpeed)), Params);
		const Ceniza::FAnimLayer* Walk = AnimSelFind(Pose, EAnimClip::Walk);
		const Ceniza::FAnimLayer* Run = AnimSelFind(Pose, EAnimClip::Run);
		if (Walk && Run)
		{
			bSawBoth = true;
			bAlwaysInStep = bAlwaysInStep && FMath::Abs(Walk->Time / WalkLength - Run->Time / RunLength) < 1e-6;
		}
		const double Phase = Walk ? Walk->Time / WalkLength : Run->Time / RunLength;
		if (PreviousPhase >= 0.0)
		{
			// The phase only moves forward, by at most the fastest cycle's share of a step (and wraps from 1 to 0).
			double Delta = Phase - PreviousPhase;
			Delta -= FMath::FloorToDouble(Delta);
			bPhaseNeverJumps = bPhaseNeverJumps && Delta <= Ceniza::FixedStepSeconds / RunLength + 1e-6;
		}
		PreviousPhase = Phase;
	}
	TestTrue(TEXT("Both clips played together"), bSawBoth);
	TestTrue(TEXT("Walk and run are always at the same point of the stride"), bAlwaysInStep);
	TestTrue(TEXT("The stride advances smoothly when the speed changes"), bPhaseNeverJumps);

	// A steady mix: the cadence is the mean of the two clips' cadences.
	Ceniza::FAnimSelector Steady;
	const double Middle = 0.5 * (Params.WalkSpeed + Params.RunSpeed);
	const Ceniza::FAnimPose First = AnimSelRun(Steady, AnimSelMoving(Middle), 1);
	const double Start = AnimSelFind(First, EAnimClip::Walk)->Time / WalkLength;
	constexpr int32 MoreSteps = 59;
	const Ceniza::FAnimPose After = AnimSelRun(Steady, AnimSelMoving(Middle), MoreSteps);
	double Advanced = AnimSelFind(After, EAnimClip::Walk)->Time / WalkLength - Start;
	Advanced -= FMath::FloorToDouble(Advanced);
	const double Cycles = 0.5 * (1.0 / WalkLength + 1.0 / RunLength) * MoreSteps * Ceniza::FixedStepSeconds;
	TestEqual(TEXT("The cadence in the middle of the mix is the mean of both"), Advanced, Cycles - FMath::FloorToDouble(Cycles), 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnimSelectorFadeTest, "CenizaYLuz.Logic.Anim.FadeDuration", CENIZA_LOGIC_TEST_FLAGS)
bool FAnimSelectorFadeTest::RunTest(const FString& Parameters)
{
	using Ceniza::EAnimClip;
	Ceniza::FAnimParams Params = CenizaTest::AnimParams();
	Params.BlendLocomotion = 0.15;
	Params.BlendAction = 0.1;

	// Rolling, then back to standing still: the fade into locomotion is the locomotion one, 9 steps of 1/60 s.
	Ceniza::FAnimSelector Selector;
	Ceniza::FAnimInput Input;
	Input.bDodging = true;
	for (int32 Step = 0; Step < 12; ++Step)
	{
		Input.DodgeTime = Step * Ceniza::FixedStepSeconds;
		Selector.Step(Input, Params);
	}
	TestFalse(TEXT("Not fading in the middle of the roll"), Selector.IsFading());
	Input.bDodging = false;
	bool bRampsLinearly = true;
	bool bFadingThroughout = true;
	bool bFormed = true;
	for (int32 Step = 1; Step <= 8; ++Step)
	{
		const Ceniza::FAnimPose Pose = Selector.Step(Input, Params);
		bFadingThroughout = bFadingThroughout && Selector.IsFading();
		bRampsLinearly = bRampsLinearly && FMath::Abs(AnimSelWeightOf(Pose, EAnimClip::Idle) - Step / 9.0) < 1e-9;
		bRampsLinearly = bRampsLinearly && FMath::Abs(AnimSelWeightOf(Pose, EAnimClip::Dodge) - (1.0 - Step / 9.0)) < 1e-9;
		bFormed = bFormed && AnimSelWellFormed(Pose);
	}
	TestTrue(TEXT("Still fading in each of the first 8 steps"), bFadingThroughout);
	TestTrue(TEXT("The idle comes in linearly"), bRampsLinearly);
	TestTrue(TEXT("Well formed while fading"), bFormed);
	const Ceniza::FAnimPose Done = Selector.Step(Input, Params);
	TestFalse(TEXT("The fade is over after exactly Anim.BlendLocomotion"), Selector.IsFading());
	TestEqual(TEXT("One clip"), Done.Count, 1);
	TestTrue(TEXT("The idle"), Done.Layers[0].Clip == EAnimClip::Idle);
	TestEqual(TEXT("At full weight"), Done.Layers[0].Weight, 1.0, AnimSelTolerance);

	// Into an action the fade is the action one: 0.1 s, 6 steps.
	Ceniza::FAnimSelector Acting;
	Ceniza::FAnimInput Idle;
	for (int32 Step = 0; Step < 10; ++Step)
	{
		Acting.Step(Idle, Params);
	}
	Ceniza::FAnimInput Rolling;
	Rolling.bDodging = true;
	bool bActionRamps = true;
	for (int32 Step = 1; Step <= 5; ++Step)
	{
		Rolling.DodgeTime = Step * Ceniza::FixedStepSeconds;
		const Ceniza::FAnimPose Pose = Acting.Step(Rolling, Params);
		bActionRamps = bActionRamps && Acting.IsFading() && FMath::Abs(AnimSelWeightOf(Pose, EAnimClip::Dodge) - Step / 6.0) < 1e-9 &&
					   FMath::Abs(Acting.GetFadeWeight() - Step / 6.0) < 1e-9;
	}
	TestTrue(TEXT("The roll comes in over 6 steps"), bActionRamps);
	Rolling.DodgeTime = 6 * Ceniza::FixedStepSeconds;
	const Ceniza::FAnimPose Rolled = Acting.Step(Rolling, Params);
	TestFalse(TEXT("The fade into the action ends after exactly Anim.BlendAction"), Acting.IsFading());
	TestEqual(TEXT("The roll alone"), Rolled.Count, 1);
	TestFalse(TEXT("The roll plays once"), Rolled.Layers[0].bLooping);

	// A fade of 0 is a cut.
	Params.BlendAction = 0.0;
	Ceniza::FAnimSelector Cut;
	for (int32 Step = 0; Step < 3; ++Step)
	{
		Cut.Step(Idle, Params);
	}
	const Ceniza::FAnimPose Cuts = Cut.Step(Rolling, Params);
	TestEqual(TEXT("A zero fade cuts at once"), Cuts.Count, 1);
	TestTrue(TEXT("The roll"), Cuts.Layers[0].Clip == EAnimClip::Dodge);
	TestFalse(TEXT("Not fading"), Cut.IsFading());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnimSelectorPriorityTest, "CenizaYLuz.Logic.Anim.StatePriority", CENIZA_LOGIC_TEST_FLAGS)
bool FAnimSelectorPriorityTest::RunTest(const FString& Parameters)
{
	using Ceniza::EAnimClip;
	const Ceniza::FAnimParams Params = CenizaTest::AnimParams();

	// Every state gets its clip once the fade is over. Order: hurt, roll, swing, fall, locomotion.
	struct FCase
	{
		const TCHAR* Name;
		Ceniza::FAnimInput Input;
		EAnimClip Expected;
		bool bLoops;
	};
	TArray<FCase> Cases;
	Ceniza::FAnimInput Input;
	Input.bGrounded = false;
	// In the air the character plays the idle for now (AirStateClip); A_Fall is the defeat collapse and is never used here.
	Cases.Add({TEXT("In the air"), Input, Ceniza::AirStateClip, true});
	TestTrue(TEXT("The air state borrows the idle until A_Air exists"), Ceniza::AirStateClip == EAnimClip::Idle);
	Input.bAttacking = true;
	Input.AttackStep = 1;
	Cases.Add({TEXT("A swing wins over the air state"), Input, EAnimClip::Attack2, false});
	Input.bDodging = true;
	Cases.Add({TEXT("A roll wins over a swing"), Input, EAnimClip::Dodge, false});
	Input.bHurt = true;
	Cases.Add({TEXT("A hit wins over a roll"), Input, EAnimClip::Hurt, false});
	Input.bDefeated = true;
	Input.DefeatTime = 5.0;
	Cases.Add({TEXT("The defeat wins over a hit: the collapse (A_Fall), held at its last pose"), Input, EAnimClip::Fall, false});
	Input.bDefeated = false;
	Ceniza::FAnimInput Third;
	Third.bAttacking = true;
	Third.AttackStep = 2;
	Cases.Add({TEXT("The third swing"), Third, EAnimClip::Attack3, false});
	Third.AttackStep = 99;
	Cases.Add({TEXT("A swing number out of range counts as the last"), Third, EAnimClip::Attack3, false});

	for (const FCase& Case : Cases)
	{
		Ceniza::FAnimSelector Selector;
		const Ceniza::FAnimPose Pose = AnimSelRun(Selector, Case.Input, 30);
		if (TestEqual(*FString::Printf(TEXT("%s: one clip"), Case.Name), Pose.Count, 1))
		{
			TestTrue(*FString::Printf(TEXT("%s: its clip"), Case.Name), Pose.Layers[0].Clip == Case.Expected);
			TestEqual(*FString::Printf(TEXT("%s: loops or not"), Case.Name), Pose.Layers[0].bLooping, Case.bLoops);
		}
	}

	// A clip that plays once holds its last pose.
	Ceniza::FAnimSelector Holding;
	Ceniza::FAnimInput Rolling;
	Rolling.bDodging = true;
	Rolling.DodgeTime = 5.0;
	const Ceniza::FAnimPose Held = AnimSelRun(Holding, Rolling, 20);
	TestEqual(TEXT("A roll past its clip holds the last pose"), Held.Layers[0].Time,
		Params.ClipLength[static_cast<int32>(EAnimClip::Dodge)], 1e-9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnimSelectorRobustTest, "CenizaYLuz.Logic.Anim.WeightsAlwaysAddUpToOne", CENIZA_LOGIC_TEST_FLAGS)
bool FAnimSelectorRobustTest::RunTest(const FString& Parameters)
{
	const Ceniza::FAnimParams Params = CenizaTest::AnimParams();
	Ceniza::FAnimSelector Selector;
	FRandomStream Stream(1234);
	bool bAlwaysWellFormed = true;
	for (int32 Step = 0; Step < 5000; ++Step)
	{
		// A jumble of states that change every step, as a player pressing everything would produce.
		Ceniza::FAnimInput Input;
		Input.Speed = Stream.FRandRange(0.0f, 800.0f);
		Input.bGrounded = Stream.FRand() > 0.2f;
		Input.bDodging = Stream.FRand() > 0.8f;
		Input.DodgeTime = Stream.FRandRange(0.0f, 0.6f);
		Input.bAttacking = Stream.FRand() > 0.7f;
		Input.AttackStep = Stream.RandRange(-1, 4);
		Input.AttackTime = Stream.FRandRange(0.0f, 0.8f);
		Input.bHurt = Stream.FRand() > 0.9f;
		Input.HurtTime = Stream.FRandRange(0.0f, 0.5f);
		bAlwaysWellFormed = bAlwaysWellFormed && AnimSelWellFormed(Selector.Step(Input, Params));
	}
	TestTrue(TEXT("Under a random jumble of states the weights add up to 1, stay in [0, 1], and times are finite"), bAlwaysWellFormed);

	// Bad numbers never produce a bad pose.
	Ceniza::FAnimInput Bad;
	Bad.Speed = std::numeric_limits<double>::quiet_NaN();
	Bad.DodgeTime = std::numeric_limits<double>::infinity();
	Bad.AttackTime = -5.0;
	Bad.bAttacking = true;
	Ceniza::FAnimSelector Careful;
	TestTrue(TEXT("Not-a-number speed and odd times give a valid pose"), AnimSelWellFormed(Careful.Step(Bad, Params)));
	Bad.bAttacking = false;
	TestTrue(TEXT("And again after the state changes"), AnimSelWellFormed(Careful.Step(Bad, Params)));

	const Ceniza::FAnimParams NoData;
	Ceniza::FAnimSelector Empty;
	TestTrue(TEXT("Clips with no length, speeds or fades in the data give a valid pose"),
		AnimSelWellFormed(Empty.Step(AnimSelMoving(300.0), NoData)));
	TestTrue(TEXT("And at rest"), AnimSelWellFormed(Empty.Step(AnimSelMoving(0.0), NoData)));

	// The same inputs always give the same poses.
	Ceniza::FAnimSelector A;
	Ceniza::FAnimSelector B;
	bool bSame = true;
	for (int32 Step = 0; Step < 300; ++Step)
	{
		Ceniza::FAnimInput Input = AnimSelMoving(Step * 2.5);
		Input.bDodging = Step % 90 > 70;
		Input.DodgeTime = (Step % 90 - 70) * Ceniza::FixedStepSeconds;
		const Ceniza::FAnimPose PoseA = A.Step(Input, Params);
		const Ceniza::FAnimPose PoseB = B.Step(Input, Params);
		bSame = bSame && PoseA.Count == PoseB.Count;
		for (int32 Index = 0; Index < PoseA.Count && bSame; ++Index)
		{
			bSame = PoseA.Layers[Index].Clip == PoseB.Layers[Index].Clip && PoseA.Layers[Index].Time == PoseB.Layers[Index].Time &&
					PoseA.Layers[Index].Weight == PoseB.Layers[Index].Weight;
		}
	}
	TestTrue(TEXT("Two selectors fed the same way agree exactly"), bSame);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
