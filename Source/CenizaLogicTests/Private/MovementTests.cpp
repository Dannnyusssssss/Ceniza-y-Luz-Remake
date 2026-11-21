#include "CenizaFixedStep.h"
#include "CenizaMovement.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	constexpr double MovementTolerance = 1e-6;

	void RunSteps(FMovementState& State, const FMovementIntent& Intent, double CameraYaw, int32 Steps)
	{
		const FMovementParams Params = CenizaTest::MovementParams();
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			StepMovement(State, Intent, CameraYaw, FixedStepSeconds, Params);
		}
	}

	FMovementIntent Forward()
	{
		FMovementIntent Intent;
		Intent.Move = FVector2D(0.0, 1.0);
		return Intent;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMovementCameraRelativeTest, "CenizaYLuz.Logic.Movement.CameraRelative", CENIZA_LOGIC_TEST_FLAGS)
bool FMovementCameraRelativeTest::RunTest(const FString& Parameters)
{
	// Camera looking along +X: forward is +X, right is +Y.
	const FVector2D Forward = CameraRelativeDirection(FVector2D(0.0, 1.0), 0.0);
	TestTrue(TEXT("Forward with the camera at yaw 0 is +X"), Forward.Equals(FVector2D(1.0, 0.0), MovementTolerance));
	const FVector2D Right = CameraRelativeDirection(FVector2D(1.0, 0.0), 0.0);
	TestTrue(TEXT("Right with the camera at yaw 0 is +Y"), Right.Equals(FVector2D(0.0, 1.0), MovementTolerance));

	// Camera turned a quarter turn: the same input goes another way.
	const FVector2D Turned = CameraRelativeDirection(FVector2D(0.0, 1.0), UE_DOUBLE_HALF_PI);
	TestTrue(TEXT("Forward with the camera at yaw 90 degrees is +Y"), Turned.Equals(FVector2D(0.0, 1.0), MovementTolerance));
	const FVector2D TurnedRight = CameraRelativeDirection(FVector2D(1.0, 0.0), UE_DOUBLE_HALF_PI);
	TestTrue(TEXT("Right with the camera at yaw 90 degrees is -X"), TurnedRight.Equals(FVector2D(-1.0, 0.0), MovementTolerance));
	const FVector2D Back = CameraRelativeDirection(FVector2D(0.0, -1.0), 0.0);
	TestTrue(TEXT("Back is -X"), Back.Equals(FVector2D(-1.0, 0.0), MovementTolerance));

	// A diagonal (two keys) is no faster than one key.
	const FVector2D Diagonal = CameraRelativeDirection(FVector2D(1.0, 1.0), 0.3);
	TestEqual(TEXT("Diagonal has length 1"), Diagonal.Size(), 1.0, MovementTolerance);
	// A half-tilted stick is half as long.
	const FVector2D Half = CameraRelativeDirection(FVector2D(0.0, 0.5), 1.2);
	TestEqual(TEXT("Half tilt has length 0.5"), Half.Size(), 0.5, MovementTolerance);
	// An over-tilted vector (a stick corner) is clamped.
	TestEqual(TEXT("Tilt above 1 is clamped"), CameraRelativeDirection(FVector2D(5.0, 0.0), 0.0).Size(), 1.0, MovementTolerance);

	// Nothing or rubbish gives no direction.
	TestTrue(TEXT("No input"), CameraRelativeDirection(FVector2D::ZeroVector, 0.7).IsZero());
	TestTrue(TEXT("Tiny input"), CameraRelativeDirection(FVector2D(1e-9, 0.0), 0.7).IsZero());
	TestTrue(TEXT("NaN input"), CameraRelativeDirection(FVector2D(NAN, 1.0), 0.0).IsZero());
	TestTrue(TEXT("NaN camera"), CameraRelativeDirection(FVector2D(0.0, 1.0), NAN).IsZero());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMovementSpeedsTest, "CenizaYLuz.Logic.Movement.WalkRunAcceleration", CENIZA_LOGIC_TEST_FLAGS)
bool FMovementSpeedsTest::RunTest(const FString& Parameters)
{
	const FMovementParams Params = CenizaTest::MovementParams();

	// Running: 600 cm/s at 4500 cm/s2 takes 0.1333 s = 8 steps.
	FMovementState Run;
	RunSteps(Run, Forward(), 0.0, 7);
	TestTrue(TEXT("Still accelerating after 7 steps"), Run.Velocity.Size() < Params.RunSpeed - 1.0);
	TestTrue(TEXT("Moving along the camera"), Run.Velocity.X > 0.0 && FMath::IsNearlyZero(Run.Velocity.Y, MovementTolerance));
	RunSteps(Run, Forward(), 0.0, 2);
	TestEqual(TEXT("Run speed reached"), Run.Velocity.Size(), Params.RunSpeed, MovementTolerance);
	RunSteps(Run, Forward(), 0.0, 60);
	TestEqual(TEXT("Run speed holds"), Run.Velocity.Size(), Params.RunSpeed, MovementTolerance);

	// Walking is slower.
	FMovementState Walk;
	FMovementIntent WalkIntent = Forward();
	WalkIntent.bWalk = true;
	RunSteps(Walk, WalkIntent, 0.0, 60);
	TestEqual(TEXT("Walk speed reached"), Walk.Velocity.Size(), Params.WalkSpeed, MovementTolerance);

	// Releasing shift while moving speeds up to the run speed; pressing it slows down to the walk speed.
	RunSteps(Walk, Forward(), 0.0, 60);
	TestEqual(TEXT("Back to running"), Walk.Velocity.Size(), Params.RunSpeed, MovementTolerance);
	RunSteps(Walk, WalkIntent, 0.0, 60);
	TestEqual(TEXT("Back to walking"), Walk.Velocity.Size(), Params.WalkSpeed, MovementTolerance);

	// A half-tilted stick gives half the speed.
	FMovementState Half;
	FMovementIntent HalfIntent;
	HalfIntent.Move = FVector2D(0.0, 0.5);
	RunSteps(Half, HalfIntent, 0.0, 60);
	TestEqual(TEXT("Half tilt: half the run speed"), Half.Velocity.Size(), Params.RunSpeed * 0.5, MovementTolerance);

	// The speed factor scales the top speed (combat slows the character down).
	FMovementState Slow;
	FMovementIntent SlowIntent = Forward();
	SlowIntent.SpeedFactor = 0.25;
	RunSteps(Slow, SlowIntent, 0.0, 60);
	TestEqual(TEXT("Speed factor"), Slow.Velocity.Size(), Params.RunSpeed * 0.25, MovementTolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMovementBrakingTest, "CenizaYLuz.Logic.Movement.Deceleration", CENIZA_LOGIC_TEST_FLAGS)
bool FMovementBrakingTest::RunTest(const FString& Parameters)
{
	FMovementState State;
	RunSteps(State, Forward(), 0.0, 30);
	const double Yaw = State.Yaw;

	// Braking from 600 at 6000 cm/s2 takes 0.1 s = 6 steps; with no input the character does not turn.
	RunSteps(State, FMovementIntent(), 0.0, 5);
	TestTrue(TEXT("Still sliding after 5 steps"), State.Velocity.Size() > 1.0);
	RunSteps(State, FMovementIntent(), 0.0, 2);
	TestTrue(TEXT("Stopped"), State.Velocity.IsZero());
	TestEqual(TEXT("Facing kept"), State.Yaw, Yaw, MovementTolerance);

	// The velocity never goes past zero (no backwards drift).
	RunSteps(State, FMovementIntent(), 0.0, 30);
	TestTrue(TEXT("Stays stopped"), State.Velocity.IsZero());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMovementTurnTest, "CenizaYLuz.Logic.Movement.Turning", CENIZA_LOGIC_TEST_FLAGS)
bool FMovementTurnTest::RunTest(const FString& Parameters)
{
	const FMovementParams Params = CenizaTest::MovementParams();
	const double PerStep = Params.TurnRate * FixedStepSeconds;

	// Facing +X, pushing right (+Y with the camera at yaw 0): turns at most the turn rate per step.
	FMovementState State;
	FMovementIntent Right;
	Right.Move = FVector2D(1.0, 0.0);
	RunSteps(State, Right, 0.0, 1);
	TestEqual(TEXT("One step turns the turn rate at most"), State.Yaw, PerStep, MovementTolerance);
	RunSteps(State, Right, 0.0, 10);
	TestEqual(TEXT("Ends facing the movement"), State.Yaw, UE_DOUBLE_HALF_PI, MovementTolerance);

	// The short way across the +-180 degree seam.
	FMovementState Seam;
	Seam.Yaw = FMath::DegreesToRadians(170.0);
	FMovementIntent Back;
	Back.Move = FVector2D(0.0, -1.0);
	// Camera yaw 0: back is -X = 180 degrees, ten degrees away: it must go up through 180, never the long way round.
	RunSteps(Seam, Back, 0.0, 1);
	TestTrue(TEXT("Turned toward 180 degrees"), FMath::Abs(WrapAngle(Seam.Yaw - UE_DOUBLE_PI)) < FMath::DegreesToRadians(10.0));

	// A step that cannot turn keeps the facing even when moving.
	FMovementState Fixed;
	FMovementIntent NoTurn = Right;
	NoTurn.bCanTurn = false;
	RunSteps(Fixed, NoTurn, 0.0, 30);
	TestEqual(TEXT("Facing kept"), Fixed.Yaw, 0.0, MovementTolerance);
	TestTrue(TEXT("Still moves"), Fixed.Velocity.Size() > 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMovementRobustTest, "CenizaYLuz.Logic.Movement.RubbishInput", CENIZA_LOGIC_TEST_FLAGS)
bool FMovementRobustTest::RunTest(const FString& Parameters)
{
	FMovementState State;
	FMovementIntent Rubbish;
	Rubbish.Move = FVector2D(NAN, INFINITY);
	RunSteps(State, Rubbish, NAN, 10);
	TestTrue(TEXT("No NaN in velocity"), FMath::IsFinite(State.Velocity.X) && FMath::IsFinite(State.Velocity.Y));
	TestTrue(TEXT("No NaN in facing"), FMath::IsFinite(State.Yaw));

	// A zero or negative step changes nothing.
	FMovementState Still;
	StepMovement(Still, Forward(), 0.0, 0.0, CenizaTest::MovementParams());
	StepMovement(Still, Forward(), 0.0, -1.0, CenizaTest::MovementParams());
	TestTrue(TEXT("Zero step does nothing"), Still.Velocity.IsZero());

	TestEqual(TEXT("Wrap 3 PI"), WrapAngle(3.0 * UE_DOUBLE_PI), UE_DOUBLE_PI, MovementTolerance);
	TestEqual(TEXT("Wrap -PI becomes PI"), WrapAngle(-UE_DOUBLE_PI), UE_DOUBLE_PI, MovementTolerance);
	TestEqual(TEXT("Wrap NaN is 0"), WrapAngle(NAN), 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMovementDeterminismTest, "CenizaYLuz.Logic.Movement.Deterministic", CENIZA_LOGIC_TEST_FLAGS)
bool FMovementDeterminismTest::RunTest(const FString& Parameters)
{
	// The same inputs always give exactly the same result.
	FMovementState A;
	FMovementState B;
	for (int32 Step = 0; Step < 600; ++Step)
	{
		FMovementIntent Intent;
		Intent.Move = FVector2D(FMath::Sin(Step * 0.05), FMath::Cos(Step * 0.03));
		Intent.bWalk = (Step / 90) % 2 == 0;
		const double CameraYaw = Step * 0.002;
		StepMovement(A, Intent, CameraYaw, FixedStepSeconds, CenizaTest::MovementParams());
		StepMovement(B, Intent, CameraYaw, FixedStepSeconds, CenizaTest::MovementParams());
	}
	TestTrue(TEXT("Same velocity"), A.Velocity == B.Velocity);
	TestEqual(TEXT("Same facing"), A.Yaw, B.Yaw);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
