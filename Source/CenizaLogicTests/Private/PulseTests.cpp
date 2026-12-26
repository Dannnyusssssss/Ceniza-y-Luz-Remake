#include "CenizaAbilityTestWorld.h"
#include "CenizaPulse.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

namespace
{
	struct FShotRun
	{
		FPulse Pulse;
		TArray<FLogicEvent> Events;
		TArray<FPulseHit> Hits;

		bool Fire(double Yaw = 0.0, double Factor = 1.0)
		{
			return Pulse.TryFire(FVector2D::ZeroVector, Yaw, Factor, PulseNumbers(), 0, Events);
		}

		/** Steps until no shot is left. Returns the steps taken. */
		int32 Fly(TConstArrayView<FBox2D> Solids, TConstArrayView<FPulseTarget> Targets, double Dt = TestDt)
		{
			int32 Steps = 0;
			while (!Pulse.GetShots().IsEmpty() && Steps < 1000)
			{
				Pulse.Advance(Dt, PulseNumbers(), Solids, Targets, ++Steps, Events, Hits);
			}
			return Steps;
		}
	};

	FPulseTarget Target(int32 Id, EPulseTargetKind Kind, double X, double Y, double Radius = 40.0)
	{
		return {Id, Kind, FVector2D(X, Y), Radius};
	}
} // namespace

CENIZA_WORLD_TEST(FPulseWaitTest, "CenizaYLuz.Logic.Pulse.WaitAndFractionForTheHud")
{
	FShotRun Run;
	TestEqual(TEXT("Ready at first"), Run.Pulse.GetCooldown().GetFractionLeft(), 0.0);
	TestTrue(TEXT("Fires"), Run.Fire());
	TestEqual(TEXT("All the wait left"), Run.Pulse.GetCooldown().GetFractionLeft(), 1.0);
	TestFalse(TEXT("Not again yet"), Run.Fire());
	for (int32 Step = 0; Step < 33; ++Step)
	{
		Run.Pulse.Advance(TestDt, PulseNumbers(), {}, {}, Step, Run.Events, Run.Hits);
	}
	TestEqual(TEXT("Half way"), Run.Pulse.GetCooldown().GetFractionLeft(), 0.5, 1.0e-6);
	for (int32 Step = 0; Step < 33; ++Step)
	{
		Run.Pulse.Advance(TestDt, PulseNumbers(), {}, {}, Step, Run.Events, Run.Hits);
	}
	TestEqual(TEXT("Ready after exactly 66 steps"), Run.Pulse.GetCooldown().GetFractionLeft(), 0.0);
	TestTrue(TEXT("Again"), Run.Fire());
	return true;
}

CENIZA_WORLD_TEST(FPulseEventsTest, "CenizaYLuz.Logic.Pulse.FlashesAreOnlyAskedFor")
{
	FShotRun Run;
	Run.Fire();
	TestEqual(TEXT("Fired"), CountEvents(Run.Events, ELogicEventType::PulseFired), 1);
	TestEqual(TEXT("One flash wanted"), CountEvents(Run.Events, ELogicEventType::FlashRequested), 1);
	TestEqual(TEXT("From the shot"), Run.Events.Last().Value, static_cast<float>(EFlashSource::PulseFired));
	const FPulseTarget Enemy = Target(3, EPulseTargetKind::Enemy, 400.0, 0.0);
	Run.Fly({}, MakeArrayView(&Enemy, 1));
	TestEqual(TEXT("And one on the hit"), CountEvents(Run.Events, ELogicEventType::FlashRequested), 2);
	TestEqual(TEXT("Ended"), CountEvents(Run.Events, ELogicEventType::PulseEnded), 1);
	return true;
}

CENIZA_WORLD_TEST(FPulseHitTest, "CenizaYLuz.Logic.Pulse.HitsTheFirstTargetOnce")
{
	FShotRun Run;
	Run.Fire(0.0, 1.5);
	const FPulseTarget Targets[] = {Target(2, EPulseTargetKind::Enemy, 900.0, 0.0), Target(1, EPulseTargetKind::Enemy, 400.0, 10.0)};
	Run.Fly({}, Targets);
	TestEqual(TEXT("One hit"), Run.Hits.Num(), 1);
	if (Run.Hits.Num() == 1)
	{
		TestEqual(TEXT("The nearest one"), Run.Hits[0].TargetId, 1);
		TestTrue(TEXT("A shot id that no swing has"), Run.Hits[0].ShotId < 0);
		TestEqual(TEXT("With the temple of the Blade"), Run.Hits[0].Damage, 21.0);
	}
	return true;
}

CENIZA_WORLD_TEST(FPulseSolidTest, "CenizaYLuz.Logic.Pulse.StopsAtSolidsEvenThinOnesInBigSteps")
{
	const FBox2D Sheet = Box(300.0, 0.0, 0.5, 200.0);
	const FPulseTarget Behind = Target(1, EPulseTargetKind::Enemy, 500.0, 0.0);
	for (const double Dt : {TestDt, 0.1, 0.5, 3.0})
	{
		FShotRun Run;
		Run.Fire();
		Run.Fly(MakeArrayView(&Sheet, 1), MakeArrayView(&Behind, 1), Dt);
		TestEqual(TEXT("Nothing behind a wall is hit"), Run.Hits.Num(), 0);
		TestTrue(TEXT("The shot is gone"), Run.Pulse.GetShots().IsEmpty());
	}
	return true;
}

CENIZA_WORLD_TEST(FPulseRangeTest, "CenizaYLuz.Logic.Pulse.EndsAtItsRange")
{
	const FPulseTarget Far = Target(1, EPulseTargetKind::Enemy, 2200.0, 0.0);
	FShotRun Run;
	Run.Fire();
	const int32 Steps = Run.Fly({}, MakeArrayView(&Far, 1));
	TestEqual(TEXT("Too far"), Run.Hits.Num(), 0);
	TestTrue(TEXT("About range / speed"), Steps >= 54 && Steps <= 56);
	return true;
}

CENIZA_WORLD_TEST(FPulseProjectileTest, "CenizaYLuz.Logic.Pulse.CutsProjectilesAndFliesOn")
{
	const FPulseTarget Targets[] = {
		Target(10, EPulseTargetKind::Projectile, 300.0, 0.0, 20.0), Target(5, EPulseTargetKind::Torch, 800.0, 0.0, 45.0)};
	FShotRun Run;
	Run.Fire();
	Run.Fly({}, Targets);
	TestEqual(TEXT("Both"), Run.Hits.Num(), 2);
	if (Run.Hits.Num() == 2)
	{
		TestEqual(TEXT("The projectile first"), Run.Hits[0].TargetId, 10);
		TestEqual(TEXT("Then the torch"), Run.Hits[1].TargetId, 5);
	}
	return true;
}

CENIZA_WORLD_TEST(FPulseBadInputTest, "CenizaYLuz.Logic.Pulse.RefusesNumbersThatAreNotFinite")
{
	const double NaN = std::numeric_limits<double>::quiet_NaN();
	FShotRun Run;
	TestFalse(TEXT("Bad yaw"), Run.Fire(NaN));
	TestFalse(TEXT("Bad place"), Run.Pulse.TryFire(FVector2D(NaN, 0.0), 0.0, 1.0, PulseNumbers(), 0, Run.Events));
	TestTrue(TEXT("Nothing spent"), Run.Pulse.GetCooldown().IsReady() && Run.Events.IsEmpty());
	TestTrue(TEXT("Fires"), Run.Fire());
	Run.Pulse.Advance(NaN, PulseNumbers(), {}, {}, 1, Run.Events, Run.Hits);
	Run.Pulse.Advance(-1.0, PulseNumbers(), {}, {}, 1, Run.Events, Run.Hits);
	TestEqual(TEXT("The shot waits"), Run.Pulse.GetShots().Num(), 1);
	Run.Pulse.Reset();
	TestTrue(TEXT("Reset leaves nothing"), Run.Pulse.GetShots().IsEmpty() && Run.Pulse.GetCooldown().IsReady());
	return true;
}

CENIZA_WORLD_TEST(FPulseAimConeTest, "CenizaYLuz.Logic.Pulse.AimHelpOnlyInsideTheCone")
{
	const FPulseTarget Near = Target(1, EPulseTargetKind::Enemy, 1000.0, 200.0);
	const FPulseTarget Aside = Target(2, EPulseTargetKind::Enemy, 500.0, 500.0);
	const FPulseTarget Targets[] = {Aside, Near};
	FPulseAim Aim = AimPulse(FVector2D::ZeroVector, 0.0, nullptr, Targets, {}, PulseNumbers());
	TestEqual(TEXT("The one in the cone"), Aim.Target, 1);
	TestEqual(TEXT("Straight at it"), Aim.Yaw, FMath::Atan2(200.0, 1000.0), 1.0e-6);
	Aim = AimPulse(FVector2D::ZeroVector, 2.5, nullptr, Targets, {}, PulseNumbers());
	TestEqual(TEXT("None in the cone"), Aim.Target, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("Where the player looks"), Aim.Yaw, 2.5);
	return true;
}

CENIZA_WORLD_TEST(FPulseAimHiddenTest, "CenizaYLuz.Logic.Pulse.NeverAimsThroughAWall")
{
	const FBox2D Wall = Box(400.0, 0.0, 10.0, 60.0);
	const FPulseTarget Targets[] = {Target(1, EPulseTargetKind::Enemy, 800.0, 0.0), Target(2, EPulseTargetKind::Crystal, 700.0, 180.0)};
	const FPulseAim Aim = AimPulse(FVector2D::ZeroVector, 0.0, nullptr, Targets, MakeArrayView(&Wall, 1), PulseNumbers());
	TestEqual(TEXT("The one in sight"), Aim.Target, 1);
	const FVector2D Locked(800.0, 0.0);
	const FPulseAim Blocked =
		AimPulse(FVector2D::ZeroVector, 0.0, &Locked, MakeArrayView(Targets, 1), MakeArrayView(&Wall, 1), PulseNumbers());
	TestEqual(TEXT("A hidden locked target is not forced"), Blocked.Yaw, 0.0);
	return true;
}

CENIZA_WORLD_TEST(FPulseAimLockTest, "CenizaYLuz.Logic.Pulse.AimsAtTheLockedTarget")
{
	const FVector2D Locked(0.0, 900.0);
	const FPulseTarget InFront = Target(1, EPulseTargetKind::Enemy, 500.0, 0.0);
	const FPulseAim Aim = AimPulse(FVector2D::ZeroVector, 0.0, &Locked, MakeArrayView(&InFront, 1), {}, PulseNumbers());
	TestEqual(TEXT("At the lock, even off the cone"), Aim.Yaw, UE_DOUBLE_HALF_PI, 1.0e-6);
	const FVector2D TooFar(0.0, 5000.0);
	const FPulseAim Far = AimPulse(FVector2D::ZeroVector, 0.0, &TooFar, MakeArrayView(&InFront, 1), {}, PulseNumbers());
	TestEqual(TEXT("Out of range: the cone"), Far.Target, 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
