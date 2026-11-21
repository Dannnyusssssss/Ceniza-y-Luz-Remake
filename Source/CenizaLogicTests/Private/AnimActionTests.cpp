#include "CenizaAnimSelector.h"
#include "CenizaFixedStep.h"
#include "CenizaPlayerMotion.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** What changed between two consecutive poses. */
	struct FAnimActJump
	{
		/** Sum, over the clips, of how much each weight moved. */
		double WeightMoved = 0.0;
		/** True if a clip that plays once jumped in time (it must move forward by at most one step). */
		bool bTimeJumped = false;
	};

	FAnimActJump AnimActCompare(const Ceniza::FAnimPose& Before, const Ceniza::FAnimPose& After)
	{
		FAnimActJump Jump;
		for (int32 Clip = 0; Clip < Ceniza::AnimClipCount; ++Clip)
		{
			double WeightBefore = 0.0;
			double WeightAfter = 0.0;
			const Ceniza::FAnimLayer* LayerBefore = nullptr;
			const Ceniza::FAnimLayer* LayerAfter = nullptr;
			for (int32 Index = 0; Index < Before.Count; ++Index)
			{
				if (static_cast<int32>(Before.Layers[Index].Clip) == Clip)
				{
					LayerBefore = &Before.Layers[Index];
					WeightBefore = LayerBefore->Weight;
				}
			}
			for (int32 Index = 0; Index < After.Count; ++Index)
			{
				if (static_cast<int32>(After.Layers[Index].Clip) == Clip)
				{
					LayerAfter = &After.Layers[Index];
					WeightAfter = LayerAfter->Weight;
				}
			}
			Jump.WeightMoved += FMath::Abs(WeightAfter - WeightBefore);
			if (LayerBefore && LayerAfter && !LayerBefore->bLooping)
			{
				const double Moved = LayerAfter->Time - LayerBefore->Time;
				Jump.bTimeJumped = Jump.bTimeJumped || Moved < -1e-9 || Moved > Ceniza::FixedStepSeconds + 1e-9;
			}
		}
		return Jump;
	}

	FString AnimActDescribe(const Ceniza::FAnimPose& Pose)
	{
		FString Text;
		for (int32 Index = 0; Index < Pose.Count; ++Index)
		{
			Text += FString::Printf(TEXT("[clip %d t=%.3f w=%.3f] "), static_cast<int32>(Pose.Layers[Index].Clip), Pose.Layers[Index].Time,
				Pose.Layers[Index].Weight);
		}
		return Text;
	}

	/** The player's logic and the selector, advanced together at 60 Hz as the game does. */
	struct FAnimActRun
	{
		Ceniza::FPlayerMotion Motion;
		Ceniza::FPlayerParams Params = CenizaTest::PlayerParams();
		Ceniza::FAnimParams AnimParams = CenizaTest::AnimParams();
		Ceniza::FAnimSelector Selector;
		TArray<Ceniza::FLogicEvent> Events;
		Ceniza::FAnimPose Previous;
		int64 StepIndex = 0;
		double WorstWeightMove = 0.0;
		/** Where the biggest move happened, for the failure message. */
		FString WorstWhere;
		bool bTimeJumped = false;

		FAnimActRun()
		{
			Motion.Reset(0.0);
			// The clips of the roll and the swings last as long as their logic, so the clip time is the logic time.
			AnimParams.ClipLength[static_cast<int32>(Ceniza::EAnimClip::Dodge)] = Params.Dodge.Duration;
			for (int32 Index = 0; Index < Ceniza::ComboStepCount; ++Index)
			{
				AnimParams.ClipLength[static_cast<int32>(Ceniza::EAnimClip::Attack1) + Index] = Params.Combo.Steps[Index].Duration;
			}
		}

		const Ceniza::FAnimPose& Step(const Ceniza::FPlayerIntent& Intent)
		{
			++StepIndex;
			Motion.Step(Intent, 0.0, Params, StepIndex, Events);
			const Ceniza::FAnimPose& Pose = Selector.Step(Ceniza::MakeAnimInput(Motion, true, false, 0.0), AnimParams);
			if (Previous.Count > 0)
			{
				const FAnimActJump Jump = AnimActCompare(Previous, Pose);
				if (Jump.WeightMoved > WorstWeightMove)
				{
					WorstWeightMove = Jump.WeightMoved;
					WorstWhere = FString::Printf(TEXT("step %lld: %s-> %s"), StepIndex, *AnimActDescribe(Previous), *AnimActDescribe(Pose));
				}
				bTimeJumped = bTimeJumped || Jump.bTimeJumped;
			}
			Previous = Pose;
			return Pose;
		}

		double MaxWeightMovePerStep() const
		{
			// The old pose goes out and the new one comes in over BlendAction, the fastest fade.
			return 2.0 * Ceniza::FixedStepSeconds / AnimParams.BlendAction + 1e-6;
		}
	};

	Ceniza::FPlayerIntent AnimActAttack()
	{
		Ceniza::FPlayerIntent Intent;
		Intent.bAttack = true;
		return Intent;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnimComboChainTest, "CenizaYLuz.Logic.Anim.ComboChainHasNoJumps", CENIZA_LOGIC_TEST_FLAGS)
bool FAnimComboChainTest::RunTest(const FString& Parameters)
{
	using Ceniza::EAnimClip;
	FAnimActRun Run;
	for (int32 Step = 0; Step < 30; ++Step)
	{
		Run.Step(Ceniza::FPlayerIntent());
	}

	// Mash the attack button through the three swings and the recovery, then rest.
	bool bSawSwing[3] = {false, false, false};
	for (int32 Step = 0; Step < 220; ++Step)
	{
		Ceniza::FPlayerIntent Intent;
		Intent.bAttack = Step < 120 && Step % 8 == 0;
		const Ceniza::FAnimPose& Pose = Run.Step(Intent);
		for (int32 Index = 0; Index < Pose.Count; ++Index)
		{
			const int32 Swing = static_cast<int32>(Pose.Layers[Index].Clip) - static_cast<int32>(EAnimClip::Attack1);
			if (Swing >= 0 && Swing < 3 && Pose.Layers[Index].Weight >= 1.0 - 1e-9)
			{
				bSawSwing[Swing] = true;
			}
		}
	}
	TestTrue(TEXT("The first swing plays on its own"), bSawSwing[0]);
	TestTrue(TEXT("The second swing plays on its own"), bSawSwing[1]);
	TestTrue(TEXT("The third swing plays on its own"), bSawSwing[2]);
	TestTrue(*FString::Printf(TEXT("Chaining the swings never moves the pose faster than the fade (worst %.3f, %s)"), Run.WorstWeightMove,
				 *Run.WorstWhere),
		Run.WorstWeightMove <= Run.MaxWeightMovePerStep());
	TestFalse(TEXT("No swing clip jumps in time"), Run.bTimeJumped);
	TestFalse(TEXT("The fight ends and the selector goes back to locomotion"), Run.Selector.IsFading());
	TestTrue(TEXT("Back at rest"), Run.Selector.GetPose().Layers[0].Clip == EAnimClip::Idle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnimHitSyncTest, "CenizaYLuz.Logic.Anim.SwingClipFollowsLogicTime", CENIZA_LOGIC_TEST_FLAGS)
bool FAnimHitSyncTest::RunTest(const FString& Parameters)
{
	using Ceniza::EAnimClip;
	FAnimActRun Run;
	int32 StepsChecked = 0;
	int32 WindowsChecked = 0;
	bool bClipFollowsLogic = true;
	bool bWindowInsideBlow = true;
	for (int32 Step = 0; Step < 240; ++Step)
	{
		Ceniza::FPlayerIntent Intent;
		Intent.bAttack = Step < 100 && Step % 8 == 0;
		const Ceniza::FAnimPose& Pose = Run.Step(Intent);
		const Ceniza::FCombo& Combo = Run.Motion.GetCombo();
		if (!Combo.IsAttacking())
		{
			continue;
		}
		const int32 Swing = Combo.GetStepIndex();
		const Ceniza::FComboStepParams& Data = Run.Params.Combo.Steps[Swing];
		const EAnimClip Clip = static_cast<EAnimClip>(static_cast<int32>(EAnimClip::Attack1) + Swing);
		const Ceniza::FAnimLayer* Layer = nullptr;
		for (int32 Index = 0; Index < Pose.Count; ++Index)
		{
			if (Pose.Layers[Index].Clip == Clip)
			{
				Layer = &Pose.Layers[Index];
			}
		}
		if (!Layer)
		{
			bClipFollowsLogic = false;
			continue;
		}
		++StepsChecked;
		// The clip is at the same moment of the swing as the logic, so its blow is where HitFrom and HitTo say.
		bClipFollowsLogic = bClipFollowsLogic && FMath::Abs(Layer->Time - FMath::Min(Combo.GetTime(), Data.Duration)) < 1e-9;
		if (Combo.IsHitWindowOpen())
		{
			++WindowsChecked;
			bWindowInsideBlow =
				bWindowInsideBlow && Layer->Time >= Data.HitFrom - 1e-9 && Layer->Time < Data.HitTo + Ceniza::FixedStepSeconds;
		}
	}
	TestTrue(TEXT("The swings were checked"), StepsChecked > 40);
	TestTrue(TEXT("The hit window opened"), WindowsChecked >= 3);
	TestTrue(TEXT("The swing's clip is always at the logic's time of the swing, from the first step of the fade"), bClipFollowsLogic);
	TestTrue(TEXT("While the blade can hurt, the clip is inside HitFrom to HitTo"), bWindowInsideBlow);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnimDodgeCancelTest, "CenizaYLuz.Logic.Anim.SwingCancelledByDodgeHasNoJumps", CENIZA_LOGIC_TEST_FLAGS)
bool FAnimDodgeCancelTest::RunTest(const FString& Parameters)
{
	using Ceniza::EAnimClip;
	FAnimActRun Run;
	for (int32 Step = 0; Step < 30; ++Step)
	{
		Run.Step(Ceniza::FPlayerIntent());
	}
	Run.Step(AnimActAttack());
	// Wait until the blade is done (HitTo), then roll: the roll cuts the swing short.
	const int32 WaitSteps = FMath::CeilToInt(Run.Params.Combo.Steps[0].HitTo / Ceniza::FixedStepSeconds) + 1;
	for (int32 Step = 0; Step < WaitSteps; ++Step)
	{
		Run.Step(Ceniza::FPlayerIntent());
	}
	TestTrue(TEXT("Still in the first swing"), Run.Motion.GetCombo().IsAttacking());
	Ceniza::FPlayerIntent Roll;
	Roll.bDodge = true;
	Roll.Move = FVector2D(0.0, 1.0);
	bool bRolled = false;
	bool bDodgeClipOnItsTime = true;
	// From the press until the roll ends: this is the cut the test is about (the fade out of the roll is a different change).
	for (int32 Step = 0; Step < 80; ++Step)
	{
		const Ceniza::FAnimPose& Pose = Run.Step(Step == 0 ? Roll : Ceniza::FPlayerIntent());
		if (bRolled && !Run.Motion.GetDodge().IsDodging())
		{
			break;
		}
		if (Run.Motion.GetDodge().IsDodging())
		{
			bRolled = true;
			for (int32 Index = 0; Index < Pose.Count; ++Index)
			{
				if (Pose.Layers[Index].Clip == EAnimClip::Dodge)
				{
					bDodgeClipOnItsTime =
						bDodgeClipOnItsTime &&
						FMath::Abs(Pose.Layers[Index].Time - FMath::Min(Run.Motion.GetDodge().GetTime(), Run.Params.Dodge.Duration)) < 1e-9;
				}
			}
		}
	}
	TestTrue(TEXT("The roll started"), bRolled);
	TestTrue(TEXT("The roll's clip is at the roll's own time"), bDodgeClipOnItsTime);
	TestTrue(*FString::Printf(TEXT("Cancelling a swing with a roll never moves the pose faster than the fade (worst %.3f, %s)"),
				 Run.WorstWeightMove, *Run.WorstWhere),
		Run.WorstWeightMove <= Run.MaxWeightMovePerStep());
	TestFalse(TEXT("No clip that plays once jumps in time"), Run.bTimeJumped);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
