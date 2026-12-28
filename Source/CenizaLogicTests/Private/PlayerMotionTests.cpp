#include "CenizaFixedStep.h"
#include "CenizaPause.h"
#include "CenizaPlayerMotion.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	constexpr double PlayerMotionTolerance = 1e-6;

	struct FRun
	{
		FPlayerMotion Motion;
		FPlayerParams Params = CenizaTest::PlayerParams();
		TArray<FLogicEvent> Events;
		FVector2D Position = FVector2D::ZeroVector;
		int64 StepIndex = 0;

		void Step(const FPlayerIntent& Intent, double CameraYaw = 0.0)
		{
			++StepIndex;
			Motion.Step(Intent, CameraYaw, Params, StepIndex, Events);
			Position += Motion.GetVelocity() * FixedStepSeconds;
		}

		void Steps(const FPlayerIntent& Intent, int32 Count, double CameraYaw = 0.0)
		{
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Step(Intent, CameraYaw);
			}
		}
	};

	FPlayerIntent Push(double Right, double Forward)
	{
		FPlayerIntent Intent;
		Intent.Move = FVector2D(Right, Forward);
		return Intent;
	}

	FPlayerIntent PressDodge(double Right, double Forward)
	{
		FPlayerIntent Intent = Push(Right, Forward);
		Intent.bDodge = true;
		return Intent;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerDodgeMotionTest, "CenizaYLuz.Logic.PlayerMotion.DodgeTravel", CENIZA_LOGIC_TEST_FLAGS)
bool FPlayerDodgeMotionTest::RunTest(const FString& Parameters)
{
	FRun Run;
	Run.Motion.Reset(0.0);

	// No direction pressed: the roll goes where the character faces (+X).
	Run.Step(PressDodge(0.0, 0.0));
	TestEqual(TEXT("Rolling"), Run.Motion.GetLocomotion(Run.Params), ELocomotion::Dodge);
	TestTrue(TEXT("Starts near the start speed"), Run.Motion.GetVelocity().Size() > 1000.0 && Run.Motion.GetVelocity().Size() <= 1100.0);
	Run.Steps(Push(0.0, 0.0), 30);
	TestEqual(TEXT("Roll over"), Run.Motion.GetDodge().GetPhase() == EDodgePhase::Dodging, false);

	// Average speed of the ease-out curve is a third of the way down: about 0.42 s * 567 cm/s = 238 cm.
	TestTrue(TEXT("Travelled about 2.4 m"), Run.Position.X > 215.0 && Run.Position.X < 260.0);
	TestEqual(TEXT("Straight line"), Run.Position.Y, 0.0, 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerDodgeDirectionTest, "CenizaYLuz.Logic.PlayerMotion.DodgeDirection", CENIZA_LOGIC_TEST_FLAGS)
bool FPlayerDodgeDirectionTest::RunTest(const FString& Parameters)
{
	FRun Run;
	Run.Motion.Reset(0.0);

	// Camera turned 90 degrees, pushing forward: the roll goes toward +Y and the character faces it at once.
	Run.Step(PressDodge(0.0, 1.0), UE_DOUBLE_HALF_PI);
	TestEqual(TEXT("Faces the roll at once"), Run.Motion.GetYaw(), UE_DOUBLE_HALF_PI, PlayerMotionTolerance);
	TestTrue(TEXT("Rolls toward +Y"), Run.Motion.GetVelocity().Y > 1000.0 && FMath::IsNearlyZero(Run.Motion.GetVelocity().X, 1e-6));

	// During the roll the player cannot steer it.
	Run.Steps(Push(-1.0, 0.0), 5, UE_DOUBLE_HALF_PI);
	TestTrue(TEXT("Direction kept"), Run.Motion.GetVelocity().Y > 500.0 && FMath::Abs(Run.Motion.GetVelocity().X) < 1e-6);

	// Pressing again during the roll or the cooldown does nothing.
	Run.Step(PressDodge(1.0, 0.0), UE_DOUBLE_HALF_PI);
	int32 Started = 0;
	for (const FLogicEvent& Event : Run.Events)
	{
		Started += Event.Type == ELogicEventType::DodgeStarted ? 1 : 0;
	}
	TestEqual(TEXT("Only one roll started"), Started, 1);

	// After roll plus cooldown, another one starts (and the events carry the step count).
	Run.Steps(Push(0.0, 0.0), 60, UE_DOUBLE_HALF_PI);
	Run.Step(PressDodge(0.0, 1.0), UE_DOUBLE_HALF_PI);
	Started = 0;
	int32 Ended = 0;
	for (const FLogicEvent& Event : Run.Events)
	{
		Started += Event.Type == ELogicEventType::DodgeStarted ? 1 : 0;
		Ended += Event.Type == ELogicEventType::DodgeEnded ? 1 : 0;
	}
	TestEqual(TEXT("Second roll started"), Started, 2);
	TestEqual(TEXT("First roll ended"), Ended, 1);
	TestEqual(TEXT("First event is at step 1"), Run.Events[0].Step, static_cast<int64>(1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerLocomotionTest, "CenizaYLuz.Logic.PlayerMotion.Locomotion", CENIZA_LOGIC_TEST_FLAGS)
bool FPlayerLocomotionTest::RunTest(const FString& Parameters)
{
	FRun Run;
	Run.Motion.Reset(0.0);
	TestEqual(TEXT("Idle at the start"), Run.Motion.GetLocomotion(Run.Params), ELocomotion::Idle);

	Run.Steps(Push(0.0, 1.0), 30);
	TestEqual(TEXT("Running"), Run.Motion.GetLocomotion(Run.Params), ELocomotion::Run);

	FPlayerIntent WalkIntent = Push(0.0, 1.0);
	WalkIntent.bWalk = true;
	Run.Steps(WalkIntent, 30);
	TestEqual(TEXT("Walking"), Run.Motion.GetLocomotion(Run.Params), ELocomotion::Walk);

	Run.Steps(Push(0.0, 0.0), 30);
	TestEqual(TEXT("Idle again"), Run.Motion.GetLocomotion(Run.Params), ELocomotion::Idle);
	TestFalse(TEXT("Not invulnerable outside the roll"), Run.Motion.IsInvulnerable(Run.Params));

	Run.Step(PressDodge(0.0, 1.0));
	Run.Steps(Push(0.0, 0.0), 3);
	TestTrue(TEXT("Invulnerable inside the window"), Run.Motion.IsInvulnerable(Run.Params));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerInterpolationTest, "CenizaYLuz.Logic.PlayerMotion.InterpolatedYaw", CENIZA_LOGIC_TEST_FLAGS)
bool FPlayerInterpolationTest::RunTest(const FString& Parameters)
{
	FRun Run;
	Run.Motion.Reset(0.0);
	Run.Step(Push(1.0, 0.0));
	TestEqual(
		TEXT("Alpha 0 is the previous facing"), Run.Motion.GetInterpolatedYaw(0.0), Run.Motion.GetPreviousYaw(), PlayerMotionTolerance);
	TestEqual(TEXT("Alpha 1 is the current facing"), Run.Motion.GetInterpolatedYaw(1.0), Run.Motion.GetYaw(), PlayerMotionTolerance);
	TestEqual(TEXT("Alpha 0.5 is in the middle"), Run.Motion.GetInterpolatedYaw(0.5), 0.5 * Run.Motion.GetYaw(), PlayerMotionTolerance);
	TestEqual(TEXT("Alpha out of range is clamped"), Run.Motion.GetInterpolatedYaw(9.0), Run.Motion.GetYaw(), PlayerMotionTolerance);

	// Across the +-180 seam it goes the short way.
	FRun Seam;
	Seam.Motion.Reset(FMath::DegreesToRadians(179.0));
	Seam.Motion.Step(PressDodge(0.0, -1.0), 0.0, Seam.Params, 1, Seam.Events);
	const double Middle = Seam.Motion.GetInterpolatedYaw(0.5);
	TestTrue(TEXT("Midway is near 180 degrees, not near 0"), FMath::Abs(Middle) > FMath::DegreesToRadians(170.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerDeterminismTest, "CenizaYLuz.Logic.PlayerMotion.Deterministic", CENIZA_LOGIC_TEST_FLAGS)
bool FPlayerDeterminismTest::RunTest(const FString& Parameters)
{
	FRun A;
	FRun B;
	A.Motion.Reset(0.3);
	B.Motion.Reset(0.3);
	for (int32 Index = 0; Index < 1200; ++Index)
	{
		FPlayerIntent Intent = Push(FMath::Sin(Index * 0.07), FMath::Cos(Index * 0.045));
		Intent.bWalk = (Index / 200) % 2 == 1;
		Intent.bDodge = Index % 97 == 0;
		const double CameraYaw = Index * 0.004;
		A.Step(Intent, CameraYaw);
		B.Step(Intent, CameraYaw);
	}
	TestTrue(TEXT("Same position"), A.Position == B.Position);
	TestTrue(TEXT("Same events"), A.Events.Num() == B.Events.Num());
	TestEqual(TEXT("Same facing"), A.Motion.GetYaw(), B.Motion.GetYaw());
	TestTrue(TEXT("Something happened"), A.Events.Num() > 0 && A.Position.Size() > 100.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPauseStateTest, "CenizaYLuz.Logic.Pause.FocusLossDoesNotResume", CENIZA_LOGIC_TEST_FLAGS)
bool FPauseStateTest::RunTest(const FString& Parameters)
{
	FPauseState Pause;
	TestFalse(TEXT("Starts running"), Pause.IsPaused());

	Pause.OnFocusLost();
	TestTrue(TEXT("Focus lost pauses"), Pause.IsPaused());
	TestTrue(TEXT("It says it was the focus"), Pause.WasPausedByFocusLoss());
	Pause.OnFocusRegained();
	TestTrue(TEXT("Focus back does NOT resume"), Pause.IsPaused());
	Pause.OnFocusLost();
	Pause.OnFocusRegained();
	TestTrue(TEXT("Still paused after more focus changes"), Pause.IsPaused());

	TestFalse(TEXT("The pause key resumes"), Pause.Toggle());
	TestFalse(TEXT("Running"), Pause.IsPaused());
	TestFalse(TEXT("No focus flag when running"), Pause.WasPausedByFocusLoss());

	// A pause by the player is not marked as focus loss, and losing focus while paused keeps that.
	TestTrue(TEXT("The pause key pauses"), Pause.Toggle());
	TestFalse(TEXT("Player pause is not a focus pause"), Pause.WasPausedByFocusLoss());
	Pause.OnFocusLost();
	TestFalse(TEXT("Focus loss on top of a player pause keeps the reason"), Pause.WasPausedByFocusLoss());

	Pause.OnFocusRegained();
	Pause.Resume();
	TestFalse(TEXT("An explicit resume works"), Pause.IsPaused());

	TestTrue(TEXT("The gamepad in use pauses the game it plays"), ShouldPauseForGamepadLoss(true, true));
	TestFalse(TEXT("Not with the keyboard in hand"), ShouldPauseForGamepadLoss(false, true));
	TestFalse(TEXT("Not in a menu"), ShouldPauseForGamepadLoss(true, false));
	Pause.OnGamepadLost();
	TestTrue(TEXT("It pauses"), Pause.IsPaused() && Pause.GetReason() == EPauseReason::GamepadLost);
	Pause.OnFocusLost();
	TestTrue(TEXT("The first reason stays"), Pause.GetReason() == EPauseReason::GamepadLost);
	Pause.Resume();
	TestTrue(TEXT("Running: no reason"), Pause.GetReason() == EPauseReason::Player);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerFaceTargetTest, "CenizaYLuz.Logic.PlayerMotion.FacesTheLockedTarget", CENIZA_LOGIC_TEST_FLAGS)
bool FPlayerFaceTargetTest::RunTest(const FString& Parameters)
{
	// Standing still, a held target turns the body toward it (at the turn rate) and keeps it there.
	FRun Run;
	Run.Motion.Reset(0.0);
	FPlayerIntent Look;
	Look.bFaceTarget = true;
	Look.TargetYaw = UE_DOUBLE_HALF_PI;
	Run.Step(Look);
	TestTrue(TEXT("It starts turning"), Run.Motion.GetYaw() > 0.0);
	TestTrue(TEXT("But not at once: at most the turn rate"), Run.Motion.GetYaw() <= Run.Params.Movement.TurnRate * FixedStepSeconds + 1e-9);
	Run.Steps(Look, 120);
	TestEqual(TEXT("It faces the target"), Run.Motion.GetYaw(), UE_DOUBLE_HALF_PI, 1e-6);

	// Walking to the right of the camera (+Y) while the target is at +X: it still looks at the target.
	FRun Sideways;
	Sideways.Motion.Reset(0.0);
	FPlayerIntent Strafe = Push(1.0, 0.0);
	Strafe.bFaceTarget = true;
	Strafe.TargetYaw = 0.0;
	Sideways.Steps(Strafe, 90);
	TestTrue(TEXT("It moves sideways"), Sideways.Position.Y > 50.0);
	TestEqual(TEXT("And keeps its face to the target"), Sideways.Motion.GetYaw(), 0.0, 1e-6);

	// Without a target the body turns where it walks, as before.
	FRun Free;
	Free.Motion.Reset(0.0);
	Free.Steps(Push(1.0, 0.0), 90);
	TestEqual(TEXT("Without a target it faces where it walks"), Free.Motion.GetYaw(), UE_DOUBLE_HALF_PI, 1e-6);

	// A roll goes where the player pushes, not toward the target.
	FRun Roll;
	Roll.Motion.Reset(0.0);
	FPlayerIntent Dodge = PressDodge(0.0, -1.0);
	Dodge.bFaceTarget = true;
	Dodge.TargetYaw = 0.0;
	Roll.Step(Dodge);
	TestTrue(TEXT("The roll is under way"), Roll.Motion.GetDodge().IsDodging());
	TestTrue(TEXT("Away from the camera's forward"), Roll.Motion.GetVelocity().X < -1.0);

	// A new swing turns toward the target.
	FRun Swing;
	Swing.Motion.Reset(UE_DOUBLE_PI * 0.5);
	FPlayerIntent Hit;
	Hit.bAttack = true;
	Hit.bFaceTarget = true;
	Hit.TargetYaw = 0.0;
	Swing.Step(Hit);
	TestEqual(TEXT("The swing faces the target"), Swing.Motion.GetYaw(), 0.0, 1e-6);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
