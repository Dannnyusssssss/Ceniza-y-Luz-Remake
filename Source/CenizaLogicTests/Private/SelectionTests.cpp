#include "CenizaSelection.h"
#include "Misc/AutomationTest.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	constexpr EAutomationTestFlags SelectionTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr double Frame = 1.0 / 60.0;
	constexpr double Tiny = 1.e-6;

	FSelectOptions Options(bool bReduceMotion = false, bool bReduceFlashing = false)
	{
		FSelectOptions Out;
		Out.bReduceMotion = bReduceMotion;
		Out.bReduceFlashing = bReduceFlashing;
		Out.WalkSpeed = 240.0;
		return Out;
	}

	void Run(FSelectScene& Scene, double Seconds)
	{
		for (double Left = Seconds; Left > Tiny; Left -= Frame)
		{
			Scene.Advance(FMath::Min(Left, Frame));
		}
	}

	/** The largest change of any value of a twin between two frames. */
	bool Near(const FSelectTwinView& A, const FSelectTwinView& B)
	{
		return FMath::Abs(A.StepCm - B.StepCm) < 4.0 && FMath::Abs(A.Facing - B.Facing) < 0.07 && FMath::Abs(A.Light - B.Light) < 0.04 &&
			   FMath::Abs(A.Blade - B.Blade) < 0.07 && FMath::Abs(A.WalkWeight - B.WalkWeight) < 0.25 &&
			   FMath::Abs(A.WalkSeconds - B.WalkSeconds) < 0.02;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSelectStartTest, "CenizaYLuz.Logic.Selection.StartAndSettle", SelectionTestFlags)

bool FSelectStartTest::RunTest(const FString& Parameters)
{
	FSelectScene Scene;
	Scene.Start(Options());
	TestEqual(TEXT("Alba has the focus"), Scene.GetFocus(), 0);
	TestEqual(TEXT("Nobody has moved"), Scene.GetTwin(0).StepCm, 0.0);
	TestEqual(TEXT("Both dim"), Scene.GetTwin(0).Light, SelectUnfocusedLight);
	TestEqual(TEXT("Camera centred"), Scene.GetCameraShift(), 0.0);

	Run(Scene, SelectSwitchSeconds / 2.0);
	TestTrue(TEXT("Half way she is walking"), Scene.GetTwin(0).WalkWeight > 0.9 && Scene.GetTwin(0).StepCm > 0.0);
	Run(Scene, SelectSwitchSeconds);
	const FSelectTwinView Alba = Scene.GetTwin(0);
	const FSelectTwinView Ciro = Scene.GetTwin(1);
	TestEqual(TEXT("One step forward"), Alba.StepCm, SelectStepCm);
	TestEqual(TEXT("Looking at the camera"), Alba.Facing, 1.0);
	TestEqual(TEXT("Full light"), Alba.Light, 1.0);
	TestEqual(TEXT("Blade lit"), Alba.Blade, 1.0);
	TestEqual(TEXT("Standing still"), Alba.WalkWeight, 0.0);
	TestTrue(TEXT("The walk covered exactly the step"), FMath::IsNearlyEqual(Alba.WalkSeconds, SelectStepCm / 240.0, Tiny));
	TestTrue(TEXT("Ciro stays on his mark, dim and unlit"),
		Ciro.StepCm == 0.0 && Ciro.Facing == 0.0 && Ciro.Blade == 0.0 && Ciro.Light == SelectUnfocusedLight);
	TestEqual(TEXT("Camera towards Alba"), Scene.GetCameraShift(), -SelectCameraShiftCm);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSelectRapidTest, "CenizaYLuz.Logic.Selection.TenQuickChanges", SelectionTestFlags)

bool FSelectRapidTest::RunTest(const FString& Parameters)
{
	// Changes at several paces, all quicker than a change takes.
	for (const int32 FramesBetween : {1, 4, 11, 17})
	{
		FSelectScene Scene;
		Scene.Start(Options());
		Run(Scene, 1.0);
		FSelectTwinView Before[2] = {Scene.GetTwin(0), Scene.GetTwin(1)};
		double CameraBefore = Scene.GetCameraShift();
		bool bSmooth = true;
		for (int32 Change = 1; Change <= 10; ++Change)
		{
			TestTrue(TEXT("The focus changes at any time"), Scene.Focus(Change % 2));
			const int32 Frames = Change == 10 ? 60 : FramesBetween;
			for (int32 Step = 0; Step < Frames; ++Step)
			{
				Scene.Advance(Frame);
				for (int32 Twin = 0; Twin < 2; ++Twin)
				{
					bSmooth &= Near(Before[Twin], Scene.GetTwin(Twin));
					Before[Twin] = Scene.GetTwin(Twin);
				}
				bSmooth &= FMath::Abs(Scene.GetCameraShift() - CameraBefore) < 2.5;
				CameraBefore = Scene.GetCameraShift();
				bSmooth &= FMath::Abs(Scene.GetCameraShift()) <= SelectCameraShiftCm + Tiny;
			}
		}
		TestTrue(TEXT("No jump in any frame"), bSmooth);
		TestEqual(TEXT("Ten changes end on Alba"), Scene.GetFocus(), 0);
		TestTrue(TEXT("Alba fully in place"),
			Scene.GetTwin(0).StepCm == SelectStepCm && Scene.GetTwin(0).Light == 1.0 && Scene.GetTwin(0).WalkWeight == 0.0);
		TestTrue(TEXT("Ciro fully back"),
			Scene.GetTwin(1).StepCm == 0.0 && Scene.GetTwin(1).Light == SelectUnfocusedLight && Scene.GetTwin(1).Blade == 0.0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSelectCalmTest, "CenizaYLuz.Logic.Selection.ReducedMotionAndFlashing", SelectionTestFlags)

bool FSelectCalmTest::RunTest(const FString& Parameters)
{
	FSelectScene Calm;
	Calm.Start(Options(true));
	Run(Calm, SelectCalmSwitchSeconds / 2.0);
	TestTrue(
		TEXT("No walking, no step"), Calm.GetTwin(0).StepCm == 0.0 && Calm.GetTwin(0).WalkWeight == 0.0 && Calm.GetCameraShift() == 0.0);
	TestTrue(TEXT("Pose and light fade"), Calm.GetTwin(0).Light > SelectUnfocusedLight && Calm.GetTwin(0).Light < 1.0);
	Run(Calm, SelectCalmSwitchSeconds / 2.0 + Frame);
	TestTrue(TEXT("Done in 0.2 s"), Calm.GetTwin(0).Light == 1.0 && Calm.GetTwin(0).Facing == 1.0);

	FSelectScene Steady;
	Steady.Start(Options(false, true));
	bool bConstant = true;
	for (int32 Step = 0; Step < 120; ++Step)
	{
		if (Step % 10 == 0)
		{
			Steady.Focus(1 - Steady.GetFocus());
		}
		Steady.Advance(Frame);
		bConstant &= Steady.GetTwin(0).Blade == SelectSteadyBlade && Steady.GetTwin(1).Blade == SelectSteadyBlade;
	}
	TestTrue(TEXT("Both Blades hold one brightness"), bConstant);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSelectTurnTest, "CenizaYLuz.Logic.Selection.Turning", SelectionTestFlags)

bool FSelectTurnTest::RunTest(const FString& Parameters)
{
	FSelectScene Scene;
	Scene.Start(Options());
	Run(Scene, 1.0);
	Scene.Turn(200.0);
	TestEqual(TEXT("Wraps the short way"), Scene.GetTwin(0).TurnDegrees, -160.0);
	TestEqual(TEXT("Only the focused one turns"), Scene.GetTwin(1).TurnDegrees, 0.0);
	Run(Scene, 1.0);
	TestEqual(TEXT("It stays as the player left it"), Scene.GetTwin(0).TurnDegrees, -160.0);
	Scene.Focus(1);
	Run(Scene, SelectSwitchSeconds + Frame);
	TestEqual(TEXT("Front again when the focus changes"), Scene.GetTwin(0).TurnDegrees, 0.0);

	Scene.Turn(90.0);
	Scene.Focus(0);
	Run(Scene, 0.05);
	Scene.Focus(1);
	const double Kept = Scene.GetTwin(1).TurnDegrees;
	TestTrue(TEXT("On its way back"), Kept > 0.0 && Kept < 90.0);
	Scene.Turn(10.0);
	Run(Scene, 1.0);
	TestEqual(TEXT("Turning again goes on from there"), Scene.GetTwin(1).TurnDegrees, Kept + 10.0);
	Scene.Turn(std::numeric_limits<double>::quiet_NaN());
	TestEqual(TEXT("Nonsense is ignored"), Scene.GetTwin(1).TurnDegrees, Kept + 10.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSelectConfirmTest, "CenizaYLuz.Logic.Selection.ConfirmPutsTheBladeOut", SelectionTestFlags)

bool FSelectConfirmTest::RunTest(const FString& Parameters)
{
	FSelectScene Scene;
	Scene.Start(Options());
	Run(Scene, 1.0);
	Scene.Skip();
	TestFalse(TEXT("Nothing to skip before choosing"), Scene.IsDone());
	Scene.Confirm();
	TestFalse(TEXT("No other choice after"), Scene.Focus(1));
	double Before = Scene.GetTwin(0).Blade;
	bool bOnlyDown = true;
	for (int32 Step = 0; Step < 47; ++Step)
	{
		Scene.Advance(Frame);
		bOnlyDown &= Scene.GetTwin(0).Blade < Before;
		Before = Scene.GetTwin(0).Blade;
	}
	TestTrue(TEXT("It only goes down"), bOnlyDown);
	TestFalse(TEXT("Not before 0.8 s"), Scene.IsDone());
	Run(Scene, 2.0 * Frame);
	TestTrue(TEXT("Out at 0.8 s"), Scene.IsDone() && Scene.GetTwin(0).Blade == 0.0);

	FSelectScene Skipped;
	Skipped.Start(Options(), 1);
	Run(Skipped, 1.0);
	Skipped.Confirm();
	Skipped.Skip();
	TestTrue(TEXT("Skipping ends it at once"), Skipped.IsDone() && Skipped.GetTwin(1).Blade == 0.0);
	Skipped.Advance(-1.0);
	Skipped.Advance(std::numeric_limits<double>::quiet_NaN());
	TestTrue(TEXT("Bad time steps change nothing"), Skipped.GetTwin(1).Light == 1.0);
	return true;
}

#endif
