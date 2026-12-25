#include "CenizaCamera.h"
#include "CenizaFixedStep.h"
#include "CenizaMovement.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	constexpr double CameraTolerance = 1e-9;
	const FLookSettings DefaultLook;

	/** Distance allowed with only a solid obstacle behind. */
	double AllowedBehind(double Solid, const FCameraParams& Params)
	{
		FCameraObstacles Found;
		Found.Solid = Solid;
		return AllowedCameraDistance(Found, Params);
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraLookTest, "CenizaYLuz.Logic.Camera.Look", CENIZA_LOGIC_TEST_FLAGS)
bool FCameraLookTest::RunTest(const FString& Parameters)
{
	const FCameraParams Params = CenizaTest::CameraParams();
	FCameraRig Rig = MakeCameraRig(0.5, Params);
	TestEqual(TEXT("Starts at the initial pitch"), Rig.Pitch, Params.InitialPitch, CameraTolerance);
	TestEqual(TEXT("Starts at the wanted distance"), Rig.Distance, Params.Distance, CameraTolerance);
	TestEqual(TEXT("Starts at the given yaw"), Rig.Yaw, 0.5, CameraTolerance);

	// Right turns the yaw up; looking up lowers the camera (pitch down).
	ApplyLook(Rig, 0.1, 0.0, DefaultLook, Params);
	TestEqual(TEXT("Yaw after turning right"), Rig.Yaw, 0.6, CameraTolerance);
	ApplyLook(Rig, 0.0, 0.1, DefaultLook, Params);
	TestEqual(TEXT("Pitch after looking up"), Rig.Pitch, Params.InitialPitch - 0.1, CameraTolerance);

	// Sensitivity multiplies, inversion flips.
	FCameraRig Sensitive = MakeCameraRig(0.0, Params);
	FLookSettings Fast;
	Fast.Sensitivity = 2.0;
	ApplyLook(Sensitive, 0.1, 0.0, Fast, Params);
	TestEqual(TEXT("Sensitivity 2 doubles the turn"), Sensitive.Yaw, 0.2, CameraTolerance);
	FCameraRig Inverted = MakeCameraRig(0.0, Params);
	FLookSettings Flip;
	Flip.bInvertX = true;
	Flip.bInvertY = true;
	ApplyLook(Inverted, 0.1, 0.1, Flip, Params);
	TestEqual(TEXT("Inverted X turns the other way"), Inverted.Yaw, -0.1, CameraTolerance);
	TestEqual(TEXT("Inverted Y looks down"), Inverted.Pitch, Params.InitialPitch + 0.1, CameraTolerance);

	// Rubbish input does nothing.
	const FCameraRig Before = Rig;
	ApplyLook(Rig, NAN, 0.0, DefaultLook, Params);
	ApplyLook(Rig, 0.0, INFINITY, DefaultLook, Params);
	TestTrue(TEXT("Non-finite look is ignored"), Rig.Yaw == Before.Yaw && Rig.Pitch == Before.Pitch);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraLimitsTest, "CenizaYLuz.Logic.Camera.PitchLimitsAndYawWrap", CENIZA_LOGIC_TEST_FLAGS)
bool FCameraLimitsTest::RunTest(const FString& Parameters)
{
	const FCameraParams Params = CenizaTest::CameraParams();
	FCameraRig Rig = MakeCameraRig(0.0, Params);

	ApplyLook(Rig, 0.0, 100.0, DefaultLook, Params);
	TestEqual(TEXT("Looking up stops at the lowest camera"), Rig.Pitch, Params.MinPitch, CameraTolerance);
	ApplyLook(Rig, 0.0, -100.0, DefaultLook, Params);
	TestEqual(TEXT("Looking down stops at the highest camera"), Rig.Pitch, Params.MaxPitch, CameraTolerance);

	// Many small turns never leave the limits.
	for (int32 Index = 0; Index < 1000; ++Index)
	{
		ApplyLook(Rig, 0.0, (Index % 7 - 3) * 0.05, DefaultLook, Params);
		if (Rig.Pitch < Params.MinPitch || Rig.Pitch > Params.MaxPitch)
		{
			AddError(TEXT("Pitch left its limits"));
			break;
		}
	}

	// Yaw wraps and stays in (-PI, PI].
	FCameraRig Spin = MakeCameraRig(0.0, Params);
	for (int32 Index = 0; Index < 100; ++Index)
	{
		ApplyLook(Spin, 0.7, 0.0, DefaultLook, Params);
		if (Spin.Yaw <= -UE_DOUBLE_PI || Spin.Yaw > UE_DOUBLE_PI)
		{
			AddError(TEXT("Yaw left (-PI, PI]"));
			break;
		}
	}

	// An initial pitch outside the limits is brought inside.
	FCameraParams Narrow = Params;
	Narrow.InitialPitch = 3.0;
	TestEqual(TEXT("Initial pitch is clamped"), MakeCameraRig(0.0, Narrow).Pitch, Params.MaxPitch, CameraTolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraNeverMovesAloneTest, "CenizaYLuz.Logic.Camera.NeverTurnsByItself", CENIZA_LOGIC_TEST_FLAGS)
bool FCameraNeverMovesAloneTest::RunTest(const FString& Parameters)
{
	const FCameraParams Params = CenizaTest::CameraParams();
	FCameraRig Rig = MakeCameraRig(1.0, Params);
	ApplyLook(Rig, 0.0, 0.2, DefaultLook, Params);
	const double Yaw = Rig.Yaw;
	const double Pitch = Rig.Pitch;

	// Ten seconds of obstacles coming and going: the distance changes, the angles never do.
	for (int32 Step = 0; Step < 600; ++Step)
	{
		const double Obstacle = (Step / 50) % 2 == 0 ? 60.0 : NoObstacle;
		UpdateCamera(
			Rig, [&](double) { return FCameraObstacles{Obstacle, NoObstacle}; }, [](double) { return NoObstacle; }, FixedStepSeconds,
			Params);
	}
	TestEqual(TEXT("Yaw unchanged"), Rig.Yaw, Yaw, 0.0);
	TestEqual(TEXT("Pitch unchanged"), Rig.Pitch, Pitch, 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraDistanceTest, "CenizaYLuz.Logic.Camera.CollisionCutInAndSmoothOut", CENIZA_LOGIC_TEST_FLAGS)
bool FCameraDistanceTest::RunTest(const FString& Parameters)
{
	const FCameraParams Params = CenizaTest::CameraParams();
	FCameraRig Rig = MakeCameraRig(0.0, Params);

	TestEqual(TEXT("Nothing in the way allows the wanted distance"), AllowedBehind(NoObstacle, Params), Params.Distance);
	TestEqual(TEXT("Obstacle at 300 leaves 300 minus the margin"), AllowedBehind(300.0, Params), 270.0);
	TestEqual(TEXT("An obstacle beyond the wanted distance changes nothing"), AllowedBehind(2000.0, Params), Params.Distance);

	// Closer: immediate cut in a single step.
	UpdateCameraDistance(Rig, 270.0, FixedStepSeconds, Params);
	TestEqual(TEXT("Cuts in at once"), Rig.Distance, 270.0, CameraTolerance);
	UpdateCameraDistance(Rig, 120.0, FixedStepSeconds, Params);
	TestEqual(TEXT("Cuts in again"), Rig.Distance, 120.0, CameraTolerance);

	// Clear: moves out smoothly, never overshoots, never faster than the exponential allows.
	double Previous = Rig.Distance;
	bool bSmooth = true;
	for (int32 Step = 0; Step < 30; ++Step)
	{
		UpdateCameraDistance(Rig, Params.Distance, FixedStepSeconds, Params);
		bSmooth = bSmooth && Rig.Distance > Previous && Rig.Distance <= Params.Distance;
		Previous = Rig.Distance;
	}
	TestTrue(TEXT("Increases every step without passing the wanted distance"), bSmooth);
	const double Blend = 1.0 - FMath::Exp(-Params.ZoomOutRate * FixedStepSeconds);
	FCameraRig One = MakeCameraRig(0.0, Params);
	One.Distance = 120.0;
	UpdateCameraDistance(One, Params.Distance, FixedStepSeconds, Params);
	TestEqual(TEXT("One step out follows the rate"), One.Distance, 120.0 + (Params.Distance - 120.0) * Blend, 1e-9);
	TestTrue(TEXT("After 0.5 s it is not back yet"), Rig.Distance < Params.Distance - 1.0);

	// And it does get there.
	for (int32 Step = 0; Step < 60 * 10; ++Step)
	{
		UpdateCameraDistance(Rig, Params.Distance, FixedStepSeconds, Params);
	}
	TestEqual(TEXT("Back at the wanted distance after a few seconds"), Rig.Distance, Params.Distance, 1e-3);

	// The same obstacle on every step keeps it where it is (no flicker).
	for (int32 Step = 0; Step < 120; ++Step)
	{
		UpdateCameraDistance(Rig, 270.0, FixedStepSeconds, Params);
		if (!FMath::IsNearlyEqual(Rig.Distance, 270.0))
		{
			AddError(TEXT("Distance moved while the obstacle stayed"));
			break;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraBackDirectionTest, "CenizaYLuz.Logic.Camera.BackDirection", CENIZA_LOGIC_TEST_FLAGS)
bool FCameraBackDirectionTest::RunTest(const FString& Parameters)
{
	FCameraRig Rig;
	Rig.Yaw = 0.0;
	Rig.Pitch = 0.0;
	TestTrue(TEXT("Camera looking along +X sits behind at -X"), CameraBackDirection(Rig).Equals(FVector(-1.0, 0.0, 0.0), 1e-9));
	Rig.Yaw = UE_DOUBLE_HALF_PI;
	TestTrue(TEXT("Looking along +Y sits at -Y"), CameraBackDirection(Rig).Equals(FVector(0.0, -1.0, 0.0), 1e-9));
	Rig.Yaw = 0.7;
	Rig.Pitch = 0.4;
	const FVector Back = CameraBackDirection(Rig);
	TestEqual(TEXT("Unit length"), Back.Size(), 1.0, 1e-9);
	TestTrue(TEXT("A positive pitch puts the camera above the target"), Back.Z > 0.0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
