#include "CenizaEnemyAnim.h"
#include "CenizaFixedStep.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	FEnemyAnimParams AnimParams(double Fade)
	{
		FEnemyAnimParams P;
		P.Fade = Fade;
		P.MoveThreshold = 10.0;
		P.ClipLength[static_cast<int32>(EEnemyClip::Idle)] = 1.0;
		P.ClipLength[static_cast<int32>(EEnemyClip::Move)] = 0.5;
		P.ClipLength[static_cast<int32>(EEnemyClip::Windup)] = 0.55;
		P.ClipLength[static_cast<int32>(EEnemyClip::Attack)] = 1.1;
		P.ClipLength[static_cast<int32>(EEnemyClip::Stagger)] = 0.35;
		P.ClipLength[static_cast<int32>(EEnemyClip::Spawn)] = 0.8;
		return P;
	}

	void Run(FEnemyAnimator& Animator, EEnemyPhase Phase, double Speed, double Seconds)
	{
		const int32 Steps = FMath::RoundToInt(Seconds * FixedStepHz);
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			Animator.Step(FixedStepSeconds, Phase, Speed);
		}
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyClipSelectTest, "CenizaYLuz.Logic.EnemyAnim.ClipByPhase", CENIZA_LOGIC_TEST_FLAGS)
bool FEnemyClipSelectTest::RunTest(const FString& Parameters)
{
	const EEnemyClip Before = EEnemyClip::Move;
	TestEqual(TEXT("Appearing"), SelectEnemyClip(EEnemyPhase::Spawning, false, Before), EEnemyClip::Spawn);
	TestEqual(TEXT("Waiting"), SelectEnemyClip(EEnemyPhase::Idle, true, Before), EEnemyClip::Idle);
	TestEqual(TEXT("Chasing and moving"), SelectEnemyClip(EEnemyPhase::Chase, true, Before), EEnemyClip::Move);
	TestEqual(TEXT("Chasing but held back"), SelectEnemyClip(EEnemyPhase::Chase, false, Before), EEnemyClip::Idle);
	TestEqual(TEXT("Circling"), SelectEnemyClip(EEnemyPhase::Circle, true, Before), EEnemyClip::Move);
	TestEqual(TEXT("Warning"), SelectEnemyClip(EEnemyPhase::Windup, true, Before), EEnemyClip::Windup);
	TestEqual(TEXT("Attacking"), SelectEnemyClip(EEnemyPhase::Active, false, Before), EEnemyClip::Attack);
	TestEqual(TEXT("Recovering goes on with the attack"), SelectEnemyClip(EEnemyPhase::Recover, false, Before), EEnemyClip::Attack);
	TestEqual(TEXT("Interrupted"), SelectEnemyClip(EEnemyPhase::Stagger, false, Before), EEnemyClip::Stagger);
	TestEqual(TEXT("Fading keeps the last clip"), SelectEnemyClip(EEnemyPhase::Dying, false, EEnemyClip::Stagger), EEnemyClip::Stagger);
	TestEqual(TEXT("Gone keeps it too"), SelectEnemyClip(EEnemyPhase::Dead, false, EEnemyClip::Attack), EEnemyClip::Attack);
	TestTrue(TEXT("Idle repeats"), IsEnemyClipLooping(EEnemyClip::Idle));
	TestTrue(TEXT("Move repeats"), IsEnemyClipLooping(EEnemyClip::Move));
	TestFalse(TEXT("The attack plays once"), IsEnemyClipLooping(EEnemyClip::Attack));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyAnimatorTest, "CenizaYLuz.Logic.EnemyAnim.PlaysAndFades", CENIZA_LOGIC_TEST_FLAGS)
bool FEnemyAnimatorTest::RunTest(const FString& Parameters)
{
	FEnemyAnimator Animator;
	Animator.Reset(AnimParams(0.12), EEnemyClip::Spawn);
	Run(Animator, EEnemyPhase::Spawning, 0.0, 0.5);
	TestEqual(TEXT("Spawn clip"), Animator.GetClip(), EEnemyClip::Spawn);
	TestEqual(TEXT("It has played 0.5 s"), Animator.GetPose().Layers[0].Time, 0.5, 1e-6);
	TestEqual(TEXT("A single layer"), Animator.GetPose().Count, 1);

	// Chase and walk: Move fades in over 0.12 s; the spawn clip fades out below it.
	Run(Animator, EEnemyPhase::Chase, 200.0, 0.05);
	TestEqual(TEXT("Move is the current clip"), Animator.GetClip(), EEnemyClip::Move);
	TestEqual(TEXT("Two layers while it fades"), Animator.GetPose().Count, 2);
	TestEqual(TEXT("The old one is the spawn clip"), Animator.GetPose().Layers[1].Clip, EEnemyClip::Spawn);
	const double Total = Animator.GetPose().Layers[0].Weight + Animator.GetPose().Layers[1].Weight;
	TestEqual(TEXT("The weights add up to one"), Total, 1.0, 1e-9);
	TestTrue(TEXT("Partway"), Animator.GetPose().Layers[0].Weight > 0.2 && Animator.GetPose().Layers[0].Weight < 0.8);
	Run(Animator, EEnemyPhase::Chase, 200.0, 0.2);
	TestEqual(TEXT("Fade over: one layer"), Animator.GetPose().Count, 1);
	TestEqual(TEXT("At full weight"), Animator.GetPose().Layers[0].Weight, 1.0);
	TestTrue(TEXT("Move repeats inside its length"), Animator.GetPose().Layers[0].Time < 0.5);

	// The attack starts from its beginning with the phase and continues through the recovery without restarting.
	Run(Animator, EEnemyPhase::Windup, 0.0, 0.3);
	TestEqual(TEXT("Windup clip"), Animator.GetClip(), EEnemyClip::Windup);
	Animator.Step(FixedStepSeconds, EEnemyPhase::Active, 0.0);
	TestEqual(TEXT("Attack clip"), Animator.GetClip(), EEnemyClip::Attack);
	TestEqual(TEXT("From its first step"), Animator.GetPose().Layers[0].Time, FixedStepSeconds, 1e-9);
	Run(Animator, EEnemyPhase::Recover, 0.0, 0.5);
	TestEqual(TEXT("Recover keeps the attack clip"), Animator.GetClip(), EEnemyClip::Attack);
	TestTrue(TEXT("Without restarting"), Animator.GetPose().Layers[0].Time > 0.5);
	Run(Animator, EEnemyPhase::Recover, 0.0, 2.0);
	TestEqual(TEXT("Held at the end of the clip"), Animator.GetPose().Layers[0].Time, 1.1, 1e-9);

	// A hit interrupts at once; death keeps the last clip.
	Animator.Step(FixedStepSeconds, EEnemyPhase::Stagger, 0.0);
	TestEqual(TEXT("Stagger clip"), Animator.GetClip(), EEnemyClip::Stagger);
	Run(Animator, EEnemyPhase::Dying, 0.0, 0.5);
	TestEqual(TEXT("Dying keeps it"), Animator.GetClip(), EEnemyClip::Stagger);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyAnimatorCutTest, "CenizaYLuz.Logic.EnemyAnim.CutWithoutFade", CENIZA_LOGIC_TEST_FLAGS)
bool FEnemyAnimatorCutTest::RunTest(const FString& Parameters)
{
	FEnemyAnimator Animator;
	Animator.Reset(AnimParams(0.0), EEnemyClip::Idle);
	Run(Animator, EEnemyPhase::Idle, 0.0, 0.25);
	Animator.Step(FixedStepSeconds, EEnemyPhase::Windup, 0.0);
	TestEqual(TEXT("A cut: one layer"), Animator.GetPose().Count, 1);
	TestEqual(TEXT("At full weight"), Animator.GetPose().Layers[0].Weight, 1.0);
	TestEqual(TEXT("Windup"), Animator.GetClip(), EEnemyClip::Windup);

	// A clip without length shows a single pose; bad deltas change nothing.
	FEnemyAnimParams NoLength;
	FEnemyAnimator Plain;
	Plain.Reset(NoLength, EEnemyClip::Idle);
	Plain.Step(0.5, EEnemyPhase::Idle, 0.0);
	TestEqual(TEXT("Time 0"), Plain.GetPose().Layers[0].Time, 0.0);
	const double Before = Animator.GetPose().Layers[0].Time;
	Animator.Step(-1.0, EEnemyPhase::Windup, 0.0);
	Animator.Step(std::numeric_limits<double>::quiet_NaN(), EEnemyPhase::Windup, 0.0);
	TestEqual(TEXT("Bad deltas are ignored"), Animator.GetPose().Layers[0].Time, Before);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
