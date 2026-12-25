#include "CenizaCamera.h"
#include "CenizaFixedStep.h"
#include "CenizaRng.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

/* The camera with something close behind: how near it comes, the raised target point and hiding the character. */

namespace
{
	double AllowedFor(double Solid, double Soft, const FCameraParams& Params)
	{
		FCameraObstacles Found;
		Found.Solid = Solid;
		Found.Soft = Soft;
		return AllowedCameraDistance(Found, Params);
	}

	/** The hiding with no pose: only the cylinder of the body. */
	bool HideAt(FCameraBodyHide& State, const FVector& Camera, double Scale, double Dt, const FCameraParams& Params)
	{
		return UpdateCameraBodyHide(State, Camera, TConstArrayView<FVector>(), Scale, Dt, Params);
	}

	/** One update against a flat world: a wall behind at any height and a ceiling the target point can reach. */
	void StepWorld(FCameraRig& Rig, double Wall, double Ceiling, double Dt, const FCameraParams& Params)
	{
		UpdateCamera(Rig, [Wall](double) { return FCameraObstacles{Wall, NoObstacle}; }, [Ceiling](double) { return Ceiling; }, Dt, Params);
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraWallFloorTest, "CenizaYLuz.Logic.Camera.ComesCloseButNeverThrough", CENIZA_LOGIC_TEST_FLAGS)
bool FCameraWallFloorTest::RunTest(const FString& Parameters)
{
	const FCameraParams Params = CenizaTest::CameraParams();

	TestEqual(TEXT("Keeps the margin below the old minimum"), AllowedFor(100.0, NoObstacle, Params), 70.0);
	TestEqual(TEXT("Stops at the wall minimum"), AllowedFor(40.0, NoObstacle, Params), Params.WallMinDistance);
	TestEqual(TEXT("A wall nearer than the minimum wins"), AllowedFor(10.0, NoObstacle, Params), 10.0);
	TestEqual(TEXT("A wall on the target point"), AllowedFor(0.0, NoObstacle, Params), 0.0);
	TestEqual(TEXT("A negative reading is not a negative distance"), AllowedFor(-5.0, NoObstacle, Params), 0.0);
	TestEqual(TEXT("A character behind does not bring it closer"), AllowedFor(NoObstacle, 40.0, Params), Params.MinDistance);
	TestEqual(TEXT("A wall behind a character still counts"), AllowedFor(100.0, 40.0, Params), 70.0);

	double Previous = 0.0;
	bool bNeverThrough = true;
	bool bContinuous = true;
	for (double Wall = 0.0; Wall <= 600.0; Wall += 0.5)
	{
		const double Allowed = AllowedFor(Wall, NoObstacle, Params);
		bNeverThrough = bNeverThrough && Allowed <= Wall && Allowed >= 0.0;
		bContinuous = bContinuous && Allowed >= Previous && Allowed - Previous <= 0.5 + 1e-9;
		Previous = Allowed;
	}
	TestTrue(TEXT("The camera is never past the wall"), bNeverThrough);
	TestTrue(TEXT("The distance grows with the room, without jumps"), bContinuous);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraOpenFieldTest, "CenizaYLuz.Logic.Camera.OpenFieldUnchanged", CENIZA_LOGIC_TEST_FLAGS)
bool FCameraOpenFieldTest::RunTest(const FString& Parameters)
{
	const FCameraParams Params = CenizaTest::CameraParams();
	// From a wall 150 cm away (and from any character) the result is the one of the plain clamp, with no raise.
	for (double Behind = 0.0; Behind <= 700.0; Behind += 1.0)
	{
		const double Plain = FMath::Clamp(Behind - Params.CollisionMargin, Params.MinDistance, Params.Distance);
		for (const bool bSolid : {true, false})
		{
			if (bSolid && Behind < Params.MinDistance + Params.CollisionMargin)
			{
				continue;
			}
			FCameraRig Rig = MakeCameraRig(0.0, Params);
			int32 Ups = 0;
			UpdateCamera(
				Rig, [&](double) { return bSolid ? FCameraObstacles{Behind, NoObstacle} : FCameraObstacles{NoObstacle, Behind}; },
				[&](double)
				{
					++Ups;
					return 0.0;
				},
				FixedStepSeconds, Params);
			if (Rig.Distance != Plain || Rig.Raise != 0.0 || Ups != 0)
			{
				AddError(FString::Printf(TEXT("Changed with %f behind: %f, raise %f"), Behind, Rig.Distance, Rig.Raise));
				return false;
			}
		}
	}
	FCameraRig Free = MakeCameraRig(0.0, Params);
	StepWorld(Free, NoObstacle, NoObstacle, FixedStepSeconds, Params);
	TestEqual(TEXT("Nothing behind: the wanted distance"), Free.Distance, Params.Distance);
	TestEqual(TEXT("And the usual framing"), CameraOffsetFromFeet(Free, 130.0),
		FVector(0.0, 0.0, 130.0) + CameraBackDirection(Free) * Params.Distance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraRaiseTest, "CenizaYLuz.Logic.Camera.TargetRisesUpClose", CENIZA_LOGIC_TEST_FLAGS)
bool FCameraRaiseTest::RunTest(const FString& Parameters)
{
	const FCameraParams Params = CenizaTest::CameraParams();
	TestEqual(TEXT("No raise from the usual minimum out"), CameraRaiseAt(Params.MinDistance, Params), 0.0);
	TestEqual(TEXT("All of it up close"), CameraRaiseAt(Params.RaiseFullDistance, Params), Params.RaiseHeight);
	TestEqual(TEXT("And closer still"), CameraRaiseAt(0.0, Params), Params.RaiseHeight);
	double Previous = Params.RaiseHeight;
	bool bContinuous = true;
	for (double Distance = 0.0; Distance <= 200.0; Distance += 0.5)
	{
		const double Raise = CameraRaiseAt(Distance, Params);
		bContinuous = bContinuous && Raise <= Previous && Previous - Raise < 1.0;
		Previous = Raise;
	}
	TestTrue(TEXT("It grows smoothly with closeness"), bContinuous);

	FCameraRig Rig = MakeCameraRig(0.0, Params);
	StepWorld(Rig, 80.0, NoObstacle, FixedStepSeconds, Params);
	TestEqual(TEXT("Raised for the distance it has"), Rig.Raise, CameraRaiseAt(50.0, Params), 1e-9);

	// Under an eave: down at once, then back up bit by bit once past it.
	StepWorld(Rig, 50.0, 40.0, FixedStepSeconds, Params);
	TestEqual(TEXT("Kept under the ceiling with the margin"), Rig.Raise, 40.0 - Params.CollisionMargin, 1e-9);
	StepWorld(Rig, 50.0, NoObstacle, FixedStepSeconds, Params);
	TestTrue(TEXT("Rises again without a jump"), Rig.Raise > 10.0 && Rig.Raise < 15.0);
	for (int32 Step = 0; Step < 600; ++Step)
	{
		StepWorld(Rig, 50.0, NoObstacle, FixedStepSeconds, Params);
	}
	TestEqual(TEXT("And gets there"), Rig.Raise, Params.RaiseHeight, 0.01);

	// Walking away from the wall the target comes down with the distance.
	Previous = Rig.Raise;
	bool bEases = true;
	for (int32 Step = 0; Step < 600; ++Step)
	{
		StepWorld(Rig, NoObstacle, NoObstacle, FixedStepSeconds, Params);
		bEases = bEases && Rig.Raise <= Previous && Previous - Rig.Raise < 8.0;
		Previous = Rig.Raise;
	}
	TestTrue(TEXT("Comes down gradually"), bEases);
	TestEqual(TEXT("Back to no raise"), Rig.Raise, 0.0);

	// Something only the raised ray finds (a low roof behind) keeps the camera in front of it.
	FCameraRig Roof = MakeCameraRig(0.0, Params);
	UpdateCamera(
		Roof, [](double Raise) { return FCameraObstacles{Raise > 0.0 ? 75.0 : 100.0, NoObstacle}; }, [](double) { return NoObstacle; },
		FixedStepSeconds, Params);
	TestEqual(TEXT("The nearer of the two ways back"), Roof.Distance, 45.0, 1e-9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraBrokenReadingsTest, "CenizaYLuz.Logic.Camera.NonFiniteReadings", CENIZA_LOGIC_TEST_FLAGS)
bool FCameraBrokenReadingsTest::RunTest(const FString& Parameters)
{
	const FCameraParams Params = CenizaTest::CameraParams();
	TestEqual(TEXT("A broken wall reading counts as nothing"), AllowedFor(NAN, NAN, Params), Params.Distance);
	TestEqual(TEXT("Infinity is nothing too"), AllowedFor(INFINITY, INFINITY, Params), Params.Distance);

	FCameraRig Rig = MakeCameraRig(0.0, Params);
	StepWorld(Rig, 60.0, NAN, NAN, Params);
	TestTrue(TEXT("Stays finite"), FMath::IsFinite(Rig.Distance) && FMath::IsFinite(Rig.Raise) && Rig.Raise == 0.0);
	UpdateCameraDistance(Rig, NAN, FixedStepSeconds, Params);
	TestEqual(TEXT("A broken distance is ignored"), Rig.Distance, 30.0);

	FCameraBodyHide Hide;
	TestFalse(TEXT("A broken position changes nothing"), HideAt(Hide, FVector(NAN, 0.0, 0.0), 1.0, 0.1, Params));
	TestFalse(TEXT("A broken scale changes nothing"), HideAt(Hide, FVector(0.0, 0.0, 100.0), NAN, 0.1, Params));
	TestTrue(TEXT("Still works afterwards"), HideAt(Hide, FVector(0.0, 0.0, 100.0), 1.0, INFINITY, Params));
	TestTrue(TEXT("A broken step does not add time"), Hide.HiddenTime == 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraBodyHideTest, "CenizaYLuz.Logic.Camera.HidesTheBodyFromInside", CENIZA_LOGIC_TEST_FLAGS)
bool FCameraBodyHideTest::RunTest(const FString& Parameters)
{
	const FCameraParams Params = CenizaTest::CameraParams();
	const double Dt = FixedStepSeconds;
	FCameraBodyHide Hide;
	TestFalse(TEXT("Shown behind"), HideAt(Hide, FVector(-200.0, 0.0, 180.0), 1.0, Dt, Params));
	TestFalse(TEXT("Shown above the head"), HideAt(Hide, FVector(-20.0, 0.0, 190.0), 1.0, Dt, Params));
	TestTrue(TEXT("Hidden at once inside the hair"), HideAt(Hide, FVector(-20.0, 0.0, 170.0), 1.0, Dt, Params));

	// Just outside, within the hysteresis: it stays hidden for as long as it lasts.
	for (int32 Step = 0; Step < 600; ++Step)
	{
		HideAt(Hide, FVector(-46.0, 0.0, 150.0), 1.0, Dt, Params);
	}
	TestTrue(TEXT("Hysteresis keeps it hidden"), Hide.bHidden);
	TestFalse(TEXT("Clearly outside after a while: shown"), HideAt(Hide, FVector(-80.0, 0.0, 150.0), 1.0, Dt, Params));

	// It does not come back before ShowDelay.
	FCameraBodyHide Short;
	HideAt(Short, FVector(0.0, 0.0, 150.0), 1.0, Dt, Params);
	TestTrue(TEXT("Not back at once"), HideAt(Short, FVector(-200.0, 0.0, 150.0), 1.0, Dt, Params));

	// A taller character reaches higher.
	FCameraBodyHide Tall;
	TestTrue(TEXT("Scaled body"), HideAt(Tall, FVector(-20.0, 0.0, 185.0), 1.04, Dt, Params));

	// A flinch throws the head back, out of the cylinder: the camera next to it hides the character too.
	const FVector Flinch[] = {FVector(-40.0, 0.0, 155.0), FVector(NAN, 0.0, 0.0)};
	const FVector Behind(-62.0, 0.0, 150.0);
	FCameraBodyHide Still;
	TestFalse(TEXT("Clear of the body standing"), HideAt(Still, Behind, 1.0, Dt, Params));
	TestTrue(TEXT("Inside the head of the flinch"), UpdateCameraBodyHide(Still, Behind, Flinch, 1.0, Dt, Params));
	FCameraBodyHide Over;
	TestFalse(TEXT("Over the hair a head point does not hide it"),
		UpdateCameraBodyHide(Over, FVector(-40.0, 0.0, Params.HideTop + 1.0), Flinch, 1.0, Dt, Params));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraBodyBlinkTest, "CenizaYLuz.Logic.Camera.NeverBlinksOverThreeTimes", CENIZA_LOGIC_TEST_FLAGS)
bool FCameraBodyBlinkTest::RunTest(const FString& Parameters)
{
	// Even with the data asking for no delay at all, any second has at most 3 changes.
	FCameraParams Params = CenizaTest::CameraParams();
	Params.ShowDelay = 0.0;
	Params.ShowInterval = 0.0;
	Params.HideHysteresis = 0.0;

	FRng Rng(1234);
	constexpr int32 StepsPerSecond = 60;
	for (int32 Run = 0; Run < 4; ++Run)
	{
		FCameraBodyHide Hide;
		TArray<int32> Changes;
		bool bWas = false;
		bool bInside = false;
		for (int32 Step = 0; Step < StepsPerSecond * 120; ++Step)
		{
			// From flipping every step to staying up to half a second or so.
			bInside = Run == 0 ? !bInside : (Rng.NextInt(0, Run * 10) == 0 ? !bInside : bInside);
			const FVector Camera = bInside ? FVector(0.0, 0.0, 150.0) : FVector(-200.0, 0.0, 150.0);
			const bool bHidden = HideAt(Hide, Camera, 1.0, FixedStepSeconds, Params);
			if (bInside && !bHidden)
			{
				AddError(TEXT("Camera inside the body with the character shown"));
				return false;
			}
			if (bHidden != bWas)
			{
				bWas = bHidden;
				Changes.Add(Step);
			}
		}
		for (int32 Index = 3; Index < Changes.Num(); ++Index)
		{
			if (Changes[Index] - Changes[Index - 3] < StepsPerSecond)
			{
				AddError(FString::Printf(TEXT("Run %d: four changes within a second at step %d"), Run, Changes[Index]));
				return false;
			}
		}
		TestTrue(TEXT("It did hide and show"), Changes.Num() > 20);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraMarkerSizeTest, "CenizaYLuz.Logic.Camera.MarkNeverFillsTheScreen", CENIZA_LOGIC_TEST_FLAGS)
bool FCameraMarkerSizeTest::RunTest(const FString& Parameters)
{
	constexpr double Reference = 530.0;
	TestEqual(TEXT("Unchanged at the reference"), MarkerDepthScale(Reference, Reference), 1.0);
	TestEqual(TEXT("Unchanged farther out"), MarkerDepthScale(2000.0, Reference), 1.0);
	TestEqual(TEXT("Continuous at the reference"), MarkerDepthScale(Reference - 0.001, Reference), 1.0, 1e-5);
	TestEqual(TEXT("Half as far, half the size"), MarkerDepthScale(Reference * 0.5, Reference), 0.5, 1e-9);

	// On screen the size goes with scale / depth: it never passes the one it has at the reference.
	bool bBounded = true;
	bool bVisible = true;
	for (double Depth = 1.0; Depth <= 1500.0; Depth += 1.0)
	{
		const double Share = MarkerDepthScale(Depth, Reference);
		bVisible = bVisible && Share > 0.0;
		bBounded = bBounded && (Depth < 10.0 || Share / Depth <= 1.0 / Reference + 1e-12);
	}
	TestTrue(TEXT("Never larger on screen"), bBounded);
	TestTrue(TEXT("Never gone"), bVisible);

	TestTrue(TEXT("No depth: tiny, not zero"), MarkerDepthScale(0.0, Reference) > 0.0 && MarkerDepthScale(0.0, Reference) < 0.02);
	TestEqual(TEXT("Behind the camera is the same"), MarkerDepthScale(-300.0, Reference), MarkerDepthScale(0.0, Reference));
	TestEqual(TEXT("A broken depth changes nothing"), MarkerDepthScale(NAN, Reference), 1.0);
	TestEqual(TEXT("An infinite depth changes nothing"), MarkerDepthScale(INFINITY, Reference), 1.0);
	TestEqual(TEXT("No reference changes nothing"), MarkerDepthScale(100.0, 0.0), 1.0);
	TestEqual(TEXT("Nor a broken one"), MarkerDepthScale(100.0, NAN), 1.0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
