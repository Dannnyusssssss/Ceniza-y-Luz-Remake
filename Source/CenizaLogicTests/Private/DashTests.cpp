#include "CenizaAbilityTestWorld.h"
#include "CenizaDash.h"
#include "CenizaRng.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

namespace
{
	constexpr double Body = 40.0;

	FDashPlan Plan(const FVector2D& From, const FVector2D& Direction, TConstArrayView<FBox2D> Solids, TConstArrayView<FBox2D> Cracks = {},
		TConstArrayView<FDashBarrier> Barriers = {})
	{
		FDashWorld World;
		World.Solids = Solids;
		World.Cracks = Cracks;
		World.Barriers = Barriers;
		World.PlayerRadius = Body;
		return PlanDash(From, Direction, World, DashNumbers());
	}

	FVector2D At(double Angle)
	{
		return FVector2D(FMath::Cos(Angle), FMath::Sin(Angle));
	}

	/** Runs a plan with a given step and returns where it ends; false if any step leaves the planned segment. */
	bool Run(const FDashPlan& DashPlan, double Dt, FVector2D& OutEnd)
	{
		FDash Dash;
		TArray<FLogicEvent> Events;
		if (!Dash.TryStart(DashPlan, DashNumbers(), 0, Events))
		{
			return false;
		}
		bool bOnSegment = true;
		for (int32 Step = 0; Step < 1000 && Dash.IsDashing(); ++Step)
		{
			Dash.Advance(Dt, Step, Events);
			bOnSegment &= DistanceToSegment(Dash.GetPosition(), DashPlan.From, DashPlan.To) < 1.0e-6;
		}
		OutEnd = Dash.GetPosition();
		return bOnSegment && !Dash.IsDashing() && CountEvents(Events, ELogicEventType::DashEnded) == 1;
	}
} // namespace

CENIZA_WORLD_TEST(FDashFullTest, "CenizaYLuz.Logic.Dash.FullDistanceAnyDirection")
{
	const FDashPlan DashPlan = Plan(FVector2D(100.0, 100.0), FVector2D(0.0, 7.0), {});
	TestTrue(TEXT("Starts"), DashPlan.bStarts);
	TestEqual(TEXT("650 cm"), DashPlan.Distance, 650.0);
	TestTrue(TEXT("Ends there"), DashPlan.To.Equals(FVector2D(100.0, 750.0), 1.0e-6));
	FVector2D End;
	TestTrue(TEXT("Runs"), Run(DashPlan, TestDt, End));
	TestTrue(TEXT("Arrives"), End.Equals(DashPlan.To, 1.0e-6));
	return true;
}

CENIZA_WORLD_TEST(FDashThinWallTest, "CenizaYLuz.Logic.Dash.NeverThroughAThinWall")
{
	const FBox2D Sheet = Box(300.0, 0.0, 0.5, 1000.0);
	const FDashPlan DashPlan = Plan(FVector2D::ZeroVector, FVector2D(1.0, 0.0), MakeArrayView(&Sheet, 1));
	TestTrue(TEXT("Stops short of it"), DashPlan.bStarts && DashPlan.To.X <= 300.0 - 0.5 - Body + DashWallSkin + 1.0e-6);
	for (const double Dt : {TestDt, 0.05, 0.24, 1.0, 1000.0})
	{
		FVector2D End;
		TestTrue(TEXT("Runs along the plan"), Run(DashPlan, Dt, End));
		TestTrue(TEXT("Never past the wall"), End.X < 300.0);
	}
	return true;
}

CENIZA_WORLD_TEST(FDashClosedRoomTest, "CenizaYLuz.Logic.Dash.NeverLeavesAClosedRoom")
{
	// Walls of 1 cm that only just meet at the corners.
	const FBox2D Walls[] = {
		Box(-300.0, 0.0, 0.5, 300.5), Box(300.0, 0.0, 0.5, 300.5), Box(0.0, -300.0, 300.5, 0.5), Box(0.0, 300.0, 300.5, 0.5)};
	FRng Rng(20261225);
	int32 Started = 0;
	for (int32 Try = 0; Try < 4000; ++Try)
	{
		const FVector2D From(Rng.NextInt(-258, 258), Rng.NextInt(-258, 258));
		const FDashPlan DashPlan = Plan(From, At(Rng.NextInt(0, 62831) / 10000.0), Walls);
		if (!DashPlan.bStarts)
		{
			continue;
		}
		++Started;
		if (FMath::Abs(DashPlan.To.X) > 261.0 || FMath::Abs(DashPlan.To.Y) > 261.0)
		{
			AddError(FString::Printf(TEXT("Out of the room from %s to %s"), *From.ToString(), *DashPlan.To.ToString()));
			return false;
		}
	}
	TestTrue(TEXT("Many did start"), Started > 2000);
	// Into each corner, exactly on the diagonal.
	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		const FDashPlan DashPlan = Plan(FVector2D::ZeroVector, At(UE_DOUBLE_PI / 4.0 + Corner * UE_DOUBLE_HALF_PI), Walls);
		TestTrue(TEXT("Stays in the corner"), FMath::Abs(DashPlan.To.X) <= 261.0 && FMath::Abs(DashPlan.To.Y) <= 261.0);
	}
	return true;
}

CENIZA_WORLD_TEST(FDashAlongWallTest, "CenizaYLuz.Logic.Dash.LeavesAndSkimsAWallItTouches")
{
	const FBox2D Wall = Box(0.0, -100.0, 1000.0, 100.0);
	const TConstArrayView<FBox2D> Walls(&Wall, 1);
	const FDashPlan Away = Plan(FVector2D(0.0, Body), FVector2D(0.0, 1.0), Walls);
	TestEqual(TEXT("Away from it"), Away.Distance, 650.0);
	const FDashPlan Along = Plan(FVector2D(-500.0, Body), FVector2D(1.0, 0.0), Walls);
	TestEqual(TEXT("Along it"), Along.Distance, 650.0);
	const FDashPlan Into = Plan(FVector2D(0.0, Body), FVector2D(0.0, -1.0), Walls);
	TestFalse(TEXT("Into it: does not start"), Into.bStarts);
	// Pressed a little inside by the physics: it can leave, never go deeper.
	const FDashPlan Pressed = Plan(FVector2D(0.0, Body - 3.0), FVector2D(0.0, 1.0), Walls);
	TestEqual(TEXT("Gets out"), Pressed.Distance, 650.0);
	TestFalse(TEXT("No deeper"), Plan(FVector2D(0.0, Body - 3.0), FVector2D(1.0, -1.0), Walls).bStarts);
	return true;
}

CENIZA_WORLD_TEST(FDashGateTest, "CenizaYLuz.Logic.Dash.StopsAtShutGatesAndTheEdge")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	FProgress Progress = Fresh(Catalog);
	FZoneObstacles Obstacles;
	BuildObstacles(Catalog, TEXT("Marsh"), Progress, Obstacles);
	const FVector2D Before(-300.0, 0.0);
	const FDashPlan Shut = PlanDash(Before, FVector2D(1.0, 0.0), Obstacles.DashWorld(), DashNumbers());
	TestTrue(TEXT("Stops at the shut gate"), Shut.To.X < -20.0);
	Progress.Gates.Add(TEXT("G.Torches"));
	BuildObstacles(Catalog, TEXT("Marsh"), Progress, Obstacles);
	const FDashPlan Open = PlanDash(Before, FVector2D(1.0, 0.0), Obstacles.DashWorld(), DashNumbers());
	TestEqual(TEXT("Through once open"), Open.Distance, 650.0);
	const FDashPlan Edge = PlanDash(FVector2D(1800.0, -900.0), FVector2D(1.0, 0.0), Obstacles.DashWorld(), DashNumbers());
	TestEqual(TEXT("Stops at the edge of the zone"), Edge.To.X, 1960.0, 1.0e-6);
	return true;
}

CENIZA_WORLD_TEST(FDashSweepTest, "CenizaYLuz.Logic.Dash.ObeysCirclesAndTheSweepOfTheWorld")
{
	const FSolidCircle Column{FVector2D(400.0, 0.0), 60.0};
	FDashWorld World;
	World.PlayerRadius = Body;
	World.Circles = MakeArrayView(&Column, 1);
	TestTrue(TEXT("Stops at the column"), PlanDash(FVector2D::ZeroVector, FVector2D(1.0, 0.0), World, DashNumbers()).To.X <= 301.0);
	World.Circles = {};
	World.SweepLimit = 200.0;
	TestEqual(TEXT("As far as the sweep"), PlanDash(FVector2D::ZeroVector, FVector2D(1.0, 0.0), World, DashNumbers()).Distance, 200.0);
	World.SweepLimit = -1.0;
	TestFalse(TEXT("Bad sweep: no Dash"), PlanDash(FVector2D::ZeroVector, FVector2D(1.0, 0.0), World, DashNumbers()).bStarts);
	World.SweepLimit = std::numeric_limits<double>::quiet_NaN();
	TestFalse(TEXT("NaN sweep: no Dash"), PlanDash(FVector2D::ZeroVector, FVector2D(1.0, 0.0), World, DashNumbers()).bStarts);
	return true;
}

CENIZA_WORLD_TEST(FDashTooShortTest, "CenizaYLuz.Logic.Dash.TooShortSpendsNothing")
{
	const FBox2D Wall = Box(150.0, 0.0, 61.0, 500.0);
	const FDashPlan DashPlan = Plan(FVector2D::ZeroVector, FVector2D(1.0, 0.0), MakeArrayView(&Wall, 1));
	TestFalse(TEXT("Under the minimum"), DashPlan.bStarts);
	FDash Dash;
	TArray<FLogicEvent> Events;
	TestFalse(TEXT("Does not start"), Dash.TryStart(DashPlan, DashNumbers(), 0, Events));
	TestTrue(TEXT("No wait, no events"), Dash.GetCooldown().IsReady() && Events.IsEmpty());
	TestFalse(TEXT("No direction"), Plan(FVector2D::ZeroVector, FVector2D::ZeroVector, {}).bStarts);
	const double NaN = std::numeric_limits<double>::quiet_NaN();
	TestFalse(TEXT("NaN from"), Plan(FVector2D(NaN, 0.0), FVector2D(1.0, 0.0), {}).bStarts);
	TestFalse(TEXT("NaN direction"), Plan(FVector2D::ZeroVector, FVector2D(NaN, 1.0), {}).bStarts);
	return true;
}

CENIZA_WORLD_TEST(FDashCrackTest, "CenizaYLuz.Logic.Dash.CrossesACrackOrStaysOnThisSide")
{
	// The great crack of the cave: 340 cm wide, so 420 cm from edge to edge for the body.
	const FBox2D Crack = Box(200.0, 0.0, 170.0, 3300.0);
	const TConstArrayView<FBox2D> Cracks(&Crack, 1);
	FRng Rng(5261);
	int32 Crossed = 0;
	for (int32 Try = 0; Try < 5000; ++Try)
	{
		// From either edge, at any distance the player may stand at, and toward any side of the other one.
		const bool bWest = Rng.NextInt(0, 1) == 0;
		const double Back = Rng.NextInt(0, 3000) / 10.0;
		const FVector2D From(bWest ? 30.0 - Body - Back : 370.0 + Body + Back, Rng.NextInt(-2000, 2000));
		const double Angle = (bWest ? 0.0 : UE_DOUBLE_PI) + Rng.NextInt(-15000, 15000) / 10000.0;
		const FDashPlan DashPlan = Plan(From, At(Angle), {}, Cracks);
		if (!DashPlan.bStarts)
		{
			continue;
		}
		if (DistanceToBox(DashPlan.To, Crack) < Body)
		{
			AddError(FString::Printf(TEXT("Ends on the crack from %s at %f"), *From.ToString(), Angle));
			return false;
		}
		Crossed += (DashPlan.To.X > 200.0) == bWest ? 1 : 0;
		// Over it, the edge it lands by is never one it snags on.
		if ((DashPlan.To.X > 200.0) == bWest && DistanceToBox(DashPlan.To, Crack) < Body)
		{
			return false;
		}
	}
	TestTrue(TEXT("Many cross"), Crossed > 800);
	const FDashPlan Straight = Plan(FVector2D(-10.0, 0.0), FVector2D(1.0, 0.0), {}, Cracks);
	TestEqual(TEXT("Straight from the edge: all the way"), Straight.Distance, 650.0);
	return true;
}

CENIZA_WORLD_TEST(FDashShortOfCrackTest, "CenizaYLuz.Logic.Dash.FallsShortOfTheFarEdge")
{
	const FBox2D Crack = Box(500.0, 0.0, 170.0, 3300.0);
	const TConstArrayView<FBox2D> Cracks(&Crack, 1);
	// 600 cm back: the Dash reaches over the near edge but not the far one.
	const FDashPlan DashPlan = Plan(FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), {}, Cracks);
	TestTrue(TEXT("Stops at the near edge"), DashPlan.bStarts && DashPlan.To.X <= 330.0 - Body);
	TestEqual(TEXT("A hair from it"), DashPlan.To.X, 330.0 - Body - DashCrackGap, 1.0e-6);
	const FDashPlan AtEdge = Plan(FVector2D(330.0 - Body - DashCrackGap, 0.0), FVector2D(1.0, 0.0), {}, Cracks);
	TestEqual(TEXT("From there it crosses"), AtEdge.Distance, 650.0);
	// A crack too wide to cross.
	const FBox2D Wide = Box(500.0, 0.0, 360.0, 600.0);
	const FDashPlan No = Plan(FVector2D(98.0, 0.0), FVector2D(1.0, 0.0), {}, MakeArrayView(&Wide, 1));
	TestFalse(TEXT("No Dash into it"), No.bStarts);
	return true;
}

CENIZA_WORLD_TEST(FDashTwoCracksTest, "CenizaYLuz.Logic.Dash.SeveralCracksAndAWallBehind")
{
	const FVector2D From(-100.0, 0.0);
	// A gap of 70 cm between them: no room for the body.
	const FBox2D Cracks[] = {Box(200.0, 0.0, 100.0, 500.0), Box(510.0, 0.0, 140.0, 500.0)};
	const FDashPlan Between = Plan(From, FVector2D(1.0, 0.0), {}, Cracks);
	TestTrue(TEXT("Back before both"), Between.bStarts && Between.To.X <= 100.0 - Body);
	const FBox2D Wall = Box(450.0, 0.0, 10.0, 500.0);
	const FDashPlan Walled = Plan(From, FVector2D(1.0, 0.0), MakeArrayView(&Wall, 1), MakeArrayView(Cracks, 1));
	TestTrue(TEXT("Stops before the wall, past the crack"), Walled.To.X >= 300.0 + Body && Walled.To.X <= 440.0);
	const FBox2D NearWall = Box(320.0, 0.0, 10.0, 500.0);
	const FDashPlan OnCrack = Plan(From, FVector2D(1.0, 0.0), MakeArrayView(&NearWall, 1), MakeArrayView(Cracks, 1));
	TestTrue(TEXT("A wall over the crack sends it back"), OnCrack.bStarts && OnCrack.To.X <= 100.0 - Body);
	return true;
}

CENIZA_WORLD_TEST(FDashCrystalTest, "CenizaYLuz.Logic.Dash.BreaksCrystalItReaches")
{
	const FDashBarrier Barriers[] = {{TEXT("Near"), Box(300.0, 0.0, 45.0, 320.0)}, {TEXT("Far"), Box(900.0, 0.0, 45.0, 320.0)}};
	const FDashPlan DashPlan = Plan(FVector2D::ZeroVector, FVector2D(1.0, 0.0), {}, {}, Barriers);
	TestEqual(TEXT("Goes through"), DashPlan.Distance, 650.0);
	TestTrue(TEXT("Breaks the near one only"), DashPlan.Broken.Num() == 1 && DashPlan.Broken[0] == FName(TEXT("Near")));
	TestEqual(TEXT("Behind is left"), Plan(FVector2D::ZeroVector, FVector2D(-1.0, 0.0), {}, {}, Barriers).Broken.Num(), 0);
	FDash Dash;
	TArray<FLogicEvent> Events;
	TestTrue(TEXT("Starts"), Dash.TryStart(DashPlan, DashNumbers(), 0, Events));
	TestEqual(TEXT("Crystal broke"), CountEvents(Events, ELogicEventType::BarrierShattered), 1);
	TestEqual(TEXT("A flash is asked for"), CountEvents(Events, ELogicEventType::FlashRequested), 1);
	return true;
}

CENIZA_WORLD_TEST(FDashWaitTest, "CenizaYLuz.Logic.Dash.WaitFractionAndCancel")
{
	const FDashPlan DashPlan = Plan(FVector2D::ZeroVector, FVector2D(1.0, 0.0), {});
	FDash Dash;
	TArray<FLogicEvent> Events;
	TestTrue(TEXT("Starts"), Dash.TryStart(DashPlan, DashNumbers(), 0, Events));
	TestEqual(TEXT("All the wait"), Dash.GetCooldown().GetFractionLeft(), 1.0);
	TestFalse(TEXT("Not while dashing"), Dash.TryStart(DashPlan, DashNumbers(), 0, Events));
	Dash.Advance(0.12, 1, Events);
	TestEqual(TEXT("Half way"), Dash.GetProgress(), 0.5, 1.0e-6);
	TestEqual(TEXT("Half the distance"), Dash.GetPosition().X, 325.0, 1.0e-6);
	Dash.Cancel();
	TestTrue(TEXT("Stops where it is"), !Dash.IsDashing() && Dash.GetPosition().X == Dash.GetPreviousPosition().X);
	TestFalse(TEXT("The wait is kept"), Dash.TryStart(DashPlan, DashNumbers(), 1, Events));
	Dash.Advance(1.68, 2, Events);
	TestEqual(TEXT("Ready"), Dash.GetCooldown().GetFractionLeft(), 0.0);
	TestTrue(TEXT("Again"), Dash.TryStart(DashPlan, DashNumbers(), 3, Events));
	Dash.Reset();
	TestTrue(TEXT("Reset"), !Dash.IsDashing() && Dash.GetCooldown().IsReady());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
