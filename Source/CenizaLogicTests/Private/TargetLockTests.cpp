#include "CenizaCamera.h"
#include "CenizaCombatTestSupport.h"
#include "CenizaTargetLock.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	FLockParams LockParams()
	{
		FLockParams P;
		P.Range = 1500.0;
		P.HalfAngle = 1.0;
		P.LoseRange = 2000.0;
		P.SwitchCooldown = 0.25;
		return P;
	}

	/** A candidate at Distance from the origin, at Angle radians (0 = +X, positive toward +Y, the player's right). */
	FLockCandidate At(int32 Id, double Distance, double Angle, bool bTargetable = true)
	{
		FLockCandidate C;
		C.Id = Id;
		C.Position = FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Distance;
		C.bTargetable = bTargetable;
		return C;
	}

	const FVector2D Origin = FVector2D::ZeroVector;
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLockAcquireTest, "CenizaYLuz.Logic.TargetLock.PicksNearestInCone", CENIZA_LOGIC_TEST_FLAGS)
bool FLockAcquireTest::RunTest(const FString& Parameters)
{
	const FLockParams Params = LockParams();
	TArray<FLogicEvent> Events;
	TArray<FLockCandidate> Candidates;
	Candidates.Add(At(1, 800.0, 0.0));
	Candidates.Add(At(2, 500.0, 0.5));
	Candidates.Add(At(3, 300.0, UE_DOUBLE_PI));
	Candidates.Add(At(4, 2000.0, 0.0));
	Candidates.Add(At(5, 200.0, 1.2));
	Candidates.Add(At(6, 100.0, 0.0, false));

	FTargetLock Lock;
	TestFalse(TEXT("No target at first"), Lock.HasTarget());
	TestTrue(TEXT("It finds one"), Lock.Acquire(Origin, 0.0, Candidates, Params, 4, Events));
	TestEqual(TEXT("The nearest one in the cone: 2 (1 is farther, 3 is behind, 4 out of range, 5 outside the cone, 6 not targetable)"),
		Lock.GetTargetId(), 2);
	TestEqual(TEXT("It reported TargetLocked"), CenizaTest::CountEventsOf(Events, ELogicEventType::TargetLocked), 1);
	TestEqual(TEXT("Naming the enemy"), Events[0].TargetId, 2);
	TestEqual(TEXT("And the step"), Events[0].Step, static_cast<int64>(4));

	// The cone follows where the player looks.
	FTargetLock Behind;
	TestTrue(TEXT("Looking backwards it picks the one behind"), Behind.Acquire(Origin, UE_DOUBLE_PI, Candidates, Params, 5, Events));
	TestEqual(TEXT("Number 3"), Behind.GetTargetId(), 3);
	FTargetLock Side;
	TestTrue(TEXT("Looking to the right (+Y) it picks the one at 1.2 rad"), Side.Acquire(Origin, 1.4, Candidates, Params, 5, Events));
	TestEqual(TEXT("Number 5"), Side.GetTargetId(), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLockConeAndRangeTest, "CenizaYLuz.Logic.TargetLock.ConeAndRangeEdges", CENIZA_LOGIC_TEST_FLAGS)
bool FLockConeAndRangeTest::RunTest(const FString& Parameters)
{
	const FLockParams Params = LockParams();
	TArray<FLogicEvent> Events;
	{
		FTargetLock Lock;
		const FLockCandidate Inside[] = {At(1, 700.0, 0.95)};
		TestTrue(TEXT("Inside the half angle"), Lock.Acquire(Origin, 0.0, Inside, Params, 1, Events));
	}
	{
		FTargetLock Lock;
		const FLockCandidate Outside[] = {At(1, 700.0, 1.05)};
		TestFalse(TEXT("Just outside the half angle"), Lock.Acquire(Origin, 0.0, Outside, Params, 1, Events));
		TestFalse(TEXT("So there is no target"), Lock.HasTarget());
	}
	{
		FTargetLock Lock;
		const FLockCandidate Left[] = {At(1, 700.0, -0.95)};
		TestTrue(TEXT("The cone is on both sides"), Lock.Acquire(Origin, 0.0, Left, Params, 1, Events));
	}
	{
		FTargetLock Lock;
		const FLockCandidate Near[] = {At(1, 1490.0, 0.0)};
		const FLockCandidate Far[] = {At(1, 1510.0, 0.0)};
		TestTrue(TEXT("Inside Range"), Lock.Acquire(Origin, 0.0, Near, Params, 1, Events));
		FTargetLock Other;
		TestFalse(TEXT("Beyond Range"), Other.Acquire(Origin, 0.0, Far, Params, 1, Events));
	}
	{
		// The angle wraps: looking at 3.0 rad, a candidate at -3.0 rad is 0.28 rad away.
		FTargetLock Lock;
		const FLockCandidate Wrapped[] = {At(1, 700.0, -3.0)};
		TestTrue(TEXT("The cone wraps around PI"), Lock.Acquire(Origin, 3.0, Wrapped, Params, 1, Events));
	}
	{
		FTargetLock Lock;
		TestFalse(TEXT("Nobody around: nothing"), Lock.Acquire(Origin, 0.0, TConstArrayView<FLockCandidate>(), Params, 1, Events));
		const FLockCandidate OnTop[] = {At(1, 0.0, 0.0)};
		TestTrue(TEXT("An enemy on top of the player counts as in front"), Lock.Acquire(Origin, 2.0, OnTop, Params, 1, Events));
	}
	TestEqual(TEXT("Failed picks reported nothing: only the successful ones did"),
		CenizaTest::CountEventsOf(Events, ELogicEventType::TargetLocked), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLockToggleTest, "CenizaYLuz.Logic.TargetLock.Toggle", CENIZA_LOGIC_TEST_FLAGS)
bool FLockToggleTest::RunTest(const FString& Parameters)
{
	const FLockParams Params = LockParams();
	const FLockCandidate Candidates[] = {At(7, 600.0, 0.0)};
	TArray<FLogicEvent> Events;
	FTargetLock Lock;
	TestTrue(TEXT("First press: locks"), Lock.Toggle(Origin, 0.0, Candidates, Params, 1, Events));
	TestEqual(TEXT("On number 7"), Lock.GetTargetId(), 7);
	TestFalse(TEXT("Second press: releases"), Lock.Toggle(Origin, 0.0, Candidates, Params, 2, Events));
	TestFalse(TEXT("No target"), Lock.HasTarget());
	TestEqual(TEXT("It reported the release"), CenizaTest::CountEventsOf(Events, ELogicEventType::TargetLost), 1);
	TestEqual(TEXT("Naming who it held"), Events.Last().TargetId, 7);
	TestFalse(TEXT("Releasing with no target does nothing"), Lock.Release(3, Events));
	TestEqual(TEXT("And reports nothing"), CenizaTest::CountEventsOf(Events, ELogicEventType::TargetLost), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLockSwitchTest, "CenizaYLuz.Logic.TargetLock.SwitchLeftRight", CENIZA_LOGIC_TEST_FLAGS)
bool FLockSwitchTest::RunTest(const FString& Parameters)
{
	const FLockParams Params = LockParams();
	TArray<FLockCandidate> Candidates;
	Candidates.Add(At(1, 800.0, -0.5));
	Candidates.Add(At(2, 700.0, 0.0));
	Candidates.Add(At(3, 800.0, 0.5));
	Candidates.Add(At(4, 800.0, 0.8));
	TArray<FLogicEvent> Events;
	FTargetLock Lock;
	Lock.Acquire(Origin, 0.0, Candidates, Params, 1, Events);
	TestEqual(TEXT("Starts on the one in front"), Lock.GetTargetId(), 2);

	TestTrue(TEXT("Switch right"), Lock.Switch(1, Origin, Candidates, Params, 2, Events));
	TestEqual(TEXT("To the next one to the right (3, not 4)"), Lock.GetTargetId(), 3);
	TestEqual(TEXT("It reported the old one lost"), Events[Events.Num() - 2].Type, ELogicEventType::TargetLost);
	TestEqual(TEXT("And the new one locked"), Events.Last().Type, ELogicEventType::TargetLocked);

	TestFalse(TEXT("The cooldown stops an immediate second switch"), Lock.Switch(1, Origin, Candidates, Params, 3, Events));
	TestEqual(TEXT("Still on 3"), Lock.GetTargetId(), 3);
	TestTrue(TEXT("The cooldown is running"), Lock.GetSwitchCooldownLeft() > 0.2);
	for (int32 Index = 0; Index < 14; ++Index)
	{
		Lock.Update(FixedStepSeconds, Origin, Candidates, Params, 4 + Index, Events);
	}
	TestFalse(TEXT("Not yet ready just before 0.25 s"), Lock.Switch(1, Origin, Candidates, Params, 20, Events));
	Lock.Update(FixedStepSeconds, Origin, Candidates, Params, 21, Events);
	Lock.Update(FixedStepSeconds, Origin, Candidates, Params, 22, Events);
	TestTrue(TEXT("Ready after 0.25 s"), Lock.Switch(1, Origin, Candidates, Params, 23, Events));
	TestEqual(TEXT("To 4"), Lock.GetTargetId(), 4);

	for (int32 Index = 0; Index < 16; ++Index)
	{
		Lock.Update(FixedStepSeconds, Origin, Candidates, Params, 30 + Index, Events);
	}
	TestFalse(TEXT("Nothing further right: no wrap-around"), Lock.Switch(1, Origin, Candidates, Params, 50, Events));
	TestEqual(TEXT("It stays on 4"), Lock.GetTargetId(), 4);
	TestTrue(TEXT("Switch left"), Lock.Switch(-1, Origin, Candidates, Params, 51, Events));
	TestEqual(TEXT("Back to 3"), Lock.GetTargetId(), 3);
	for (int32 Index = 0; Index < 16; ++Index)
	{
		Lock.Update(FixedStepSeconds, Origin, Candidates, Params, 60 + Index, Events);
	}
	TestTrue(TEXT("Left again"), Lock.Switch(-1, Origin, Candidates, Params, 80, Events));
	TestEqual(TEXT("To 2"), Lock.GetTargetId(), 2);

	FTargetLock None;
	TestFalse(TEXT("No target: nothing to switch"), None.Switch(1, Origin, Candidates, Params, 1, Events));
	TestFalse(TEXT("A zero direction does nothing"), Lock.Switch(0, Origin, Candidates, Params, 100, Events));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLockLossTest, "CenizaYLuz.Logic.TargetLock.LostWhenGone", CENIZA_LOGIC_TEST_FLAGS)
bool FLockLossTest::RunTest(const FString& Parameters)
{
	const FLockParams Params = LockParams();
	TArray<FLogicEvent> Events;
	TArray<FLockCandidate> Candidates;
	Candidates.Add(At(1, 600.0, 0.0));
	Candidates.Add(At(2, 900.0, 0.3));

	// It dies (it stops being targetable).
	FTargetLock Dead;
	Dead.Acquire(Origin, 0.0, Candidates, Params, 1, Events);
	Candidates[0].bTargetable = false;
	Dead.Update(FixedStepSeconds, Origin, Candidates, Params, 2, Events);
	TestFalse(TEXT("Lost when the enemy cannot be targeted"), Dead.HasTarget());
	TestEqual(TEXT("It reported the loss"), CenizaTest::CountEventsOf(Events, ELogicEventType::TargetLost), 1);
	TestEqual(TEXT("It does not jump to another one by itself"), Dead.GetTargetId(), static_cast<int32>(INDEX_NONE));

	// It is removed from the list.
	Candidates[0].bTargetable = true;
	FTargetLock Removed;
	Removed.Acquire(Origin, 0.0, Candidates, Params, 3, Events);
	Candidates.RemoveAt(0);
	Removed.Update(FixedStepSeconds, Origin, Candidates, Params, 4, Events);
	TestFalse(TEXT("Lost when the enemy is gone"), Removed.HasTarget());

	// It goes beyond LoseRange (2000), not beyond Range (1500).
	TArray<FLockCandidate> Walker;
	Walker.Add(At(5, 1000.0, 0.0));
	FTargetLock Far;
	Far.Acquire(Origin, 0.0, Walker, Params, 5, Events);
	Walker[0] = At(5, 1900.0, 0.0);
	Far.Update(FixedStepSeconds, Origin, Walker, Params, 6, Events);
	TestTrue(TEXT("Kept at 1900 cm: past Range but inside LoseRange"), Far.HasTarget());
	Walker[0] = At(5, 2050.0, 0.0);
	Far.Update(FixedStepSeconds, Origin, Walker, Params, 7, Events);
	TestFalse(TEXT("Lost beyond LoseRange"), Far.HasTarget());

	// While it holds the target, it follows it.
	Walker[0] = At(5, 800.0, 0.0);
	FTargetLock Follow;
	Follow.Acquire(Origin, 0.0, Walker, Params, 8, Events);
	Walker[0] = At(5, 800.0, 0.6);
	Follow.Update(FixedStepSeconds, Origin, Walker, Params, 9, Events);
	TestEqual(TEXT("The remembered position follows the enemy"), Follow.GetTargetPosition().Y, 800.0 * FMath::Sin(0.6), 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLockFacingAndCameraTest, "CenizaYLuz.Logic.TargetLock.FacingAndCameraUntouched", CENIZA_LOGIC_TEST_FLAGS)
bool FLockFacingAndCameraTest::RunTest(const FString& Parameters)
{
	const FLockParams Params = LockParams();
	const FCameraParams CameraParams = CenizaTest::CameraParams();
	const FCameraRig Before = MakeCameraRig(0.7, CameraParams);
	FCameraRig Rig = Before;

	TArray<FLogicEvent> Events;
	TArray<FLockCandidate> Candidates;
	Candidates.Add(At(1, 800.0, 0.8));
	Candidates.Add(At(2, 900.0, 1.4));
	FTargetLock Lock;
	double Yaw = 0.0;
	TestFalse(TEXT("No facing without a target"), Lock.GetFacingYaw(Origin, Yaw));

	// The view yaw is only an input; the rig is never handed to the lock, so nothing here can turn it.
	Lock.Acquire(Origin, Rig.Yaw, Candidates, Params, 1, Events);
	TestTrue(TEXT("There is a target"), Lock.HasTarget());
	TestTrue(TEXT("The character should face it"), Lock.GetFacingYaw(Origin, Yaw));
	TestEqual(TEXT("Toward the enemy at 0.8 rad"), Yaw, 0.8, 1e-9);
	Lock.Switch(1, Origin, Candidates, Params, 2, Events);
	Lock.Update(FixedStepSeconds, Origin, Candidates, Params, 3, Events);
	TestTrue(TEXT("After switching, toward the new one"), Lock.GetFacingYaw(Origin, Yaw) && FMath::IsNearlyEqual(Yaw, 1.4, 1e-9));
	Lock.Release(4, Events);
	TestEqual(TEXT("The camera yaw is untouched"), Rig.Yaw, Before.Yaw);
	TestEqual(TEXT("The camera pitch is untouched"), Rig.Pitch, Before.Pitch);
	TestEqual(TEXT("The camera distance is untouched"), Rig.Distance, Before.Distance);

	// The facing is relative to where the player stands.
	FTargetLock Moved;
	const FLockCandidate One[] = {At(1, 500.0, 0.0)};
	Moved.Acquire(Origin, 0.0, One, Params, 1, Events);
	TestTrue(TEXT("From another position"), Moved.GetFacingYaw(FVector2D(500.0, -500.0), Yaw));
	TestEqual(TEXT("It is straight at +Y from there"), Yaw, UE_DOUBLE_HALF_PI, 1e-9);
	TestFalse(TEXT("On top of the target there is no direction"), Moved.GetFacingYaw(FVector2D(500.0, 0.0), Yaw));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
