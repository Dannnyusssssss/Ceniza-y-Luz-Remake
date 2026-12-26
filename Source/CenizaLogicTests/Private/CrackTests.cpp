#include "CenizaAbilityTestWorld.h"
#include "CenizaCrackGuard.h"
#include "CenizaRng.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

namespace
{
	constexpr double Body = 40.0;

	FCrackWorld World(TConstArrayView<FBox2D> Cracks, TConstArrayView<FBox2D> Solids = {})
	{
		return {Cracks, Solids, Body};
	}

	/** True if after being put back at Return the player is fine and can walk away from there. */
	bool IsNotStuck(FCrackGuard& Guard, const FVector2D& Return, const FCrackWorld& Ground)
	{
		FVector2D Unused;
		if (Guard.Update(Return, false, Ground, FVector2D::ZeroVector, Unused) || !IsStandable(Return, Ground))
		{
			return false;
		}
		int32 Ways = 0;
		for (const FVector2D& Way : {FVector2D(30.0, 0.0), FVector2D(-30.0, 0.0), FVector2D(0.0, 30.0), FVector2D(0.0, -30.0)})
		{
			Ways += !BlockWalkAtCracks(Return, Return + Way, Ground).Equals(Return, 1.0) ? 1 : 0;
		}
		return Ways > 0;
	}
} // namespace

CENIZA_WORLD_TEST(FCrackWalkTest, "CenizaYLuz.Logic.Crack.ShutsTheWayOnFoot")
{
	const FBox2D Crack = Box(200.0, 0.0, 100.0, 500.0);
	const FCrackWorld Ground = World(MakeArrayView(&Crack, 1));
	FVector2D Position = FVector2D::ZeroVector;
	for (int32 Step = 0; Step < 200; ++Step)
	{
		Position = BlockWalkAtCracks(Position, Position + FVector2D(10.0, 0.0), Ground);
	}
	TestTrue(TEXT("Never over it"), DistanceToBox(Position, Crack) >= Body);
	TestTrue(TEXT("Up to its edge"), Position.X > 100.0 - Body - 25.0);
	const FVector2D Slid = BlockWalkAtCracks(Position, Position + FVector2D(10.0, 10.0), Ground);
	TestTrue(TEXT("Slides along the edge"), Slid.Y > Position.Y && DistanceToBox(Slid, Crack) >= Body);
	const FVector2D Away = BlockWalkAtCracks(Position, Position - FVector2D(100.0, 0.0), Ground);
	TestTrue(TEXT("Free to leave"), Away.Equals(Position - FVector2D(100.0, 0.0), 1.0e-6));
	return true;
}

CENIZA_WORLD_TEST(FCrackLongStepTest, "CenizaYLuz.Logic.Crack.ALongStepCannotJumpIt")
{
	const FBox2D Crack = Box(200.0, 0.0, 5.0, 500.0);
	const FVector2D To = BlockWalkAtCracks(FVector2D::ZeroVector, FVector2D(5000.0, 0.0), World(MakeArrayView(&Crack, 1)));
	TestTrue(TEXT("Stays on this side"), To.X <= 195.0 - Body);
	const double NaN = std::numeric_limits<double>::quiet_NaN();
	const FVector2D From(7.0, 8.0);
	TestTrue(TEXT("A bad step does not move"), BlockWalkAtCracks(From, FVector2D(NaN, 0.0), World({})) == From);
	return true;
}

CENIZA_WORLD_TEST(FCrackReturnTest, "CenizaYLuz.Logic.Crack.PutsBackOnTheLastSafeEdge")
{
	const FBox2D Crack = Box(500.0, 0.0, 170.0, 1000.0);
	const FCrackWorld Ground = World(MakeArrayView(&Crack, 1));
	FCrackGuard Guard;
	Guard.Reset(FVector2D::ZeroVector);
	FVector2D Return;
	for (double X = 0.0; X <= 290.0; X += 10.0)
	{
		TestFalse(TEXT("Safe ground"), Guard.Update(FVector2D(X, 100.0), false, Ground, FVector2D::ZeroVector, Return));
	}
	TestTrue(TEXT("Pushed in"), Guard.Update(FVector2D(450.0, 100.0), false, Ground, FVector2D::ZeroVector, Return));
	TestTrue(TEXT("To the edge it left"), Return.X >= 260.0 && Return.X <= 330.0 - Body - FCrackGuard::SafeMargin + 1.0);
	TestEqual(TEXT("Where it was"), Return.Y, 100.0);
	TestTrue(TEXT("Not stuck there"), IsNotStuck(Guard, Return, Ground));
	return true;
}

CENIZA_WORLD_TEST(FCrackDashingTest, "CenizaYLuz.Logic.Crack.TheDashMayBeOverIt")
{
	const FBox2D Crack = Box(500.0, 0.0, 170.0, 1000.0);
	const FCrackWorld Ground = World(MakeArrayView(&Crack, 1));
	FCrackGuard Guard;
	Guard.Reset(FVector2D::ZeroVector);
	FVector2D Return;
	TestFalse(TEXT("Dashing over it"), Guard.Update(FVector2D(500.0, 0.0), true, Ground, FVector2D::ZeroVector, Return));
	TestTrue(TEXT("Cut short over it"), Guard.Update(FVector2D(500.0, 0.0), false, Ground, FVector2D::ZeroVector, Return));
	TestTrue(TEXT("Back to the start"), Return.Equals(FVector2D::ZeroVector));
	return true;
}

CENIZA_WORLD_TEST(FCrackClosedDoorTest, "CenizaYLuz.Logic.Crack.NeverBackThroughAShutDoor")
{
	const FBox2D Crack = Box(600.0, 0.0, 100.0, 1000.0);
	const FBox2D Door = Box(250.0, 0.0, 10.0, 1000.0);
	const TConstArrayView<FBox2D> Cracks(&Crack, 1);
	FCrackGuard Guard;
	Guard.Reset(FVector2D::ZeroVector);
	FVector2D Return;
	// The door is open while the player walks to the far side of it, and shuts behind.
	for (double X = 0.0; X <= 400.0; X += 20.0)
	{
		Guard.Update(FVector2D(X, 0.0), false, World(Cracks), FVector2D::ZeroVector, Return);
	}
	for (double Y = 0.0; Y <= 400.0; Y += 50.0)
	{
		Guard.Update(FVector2D(100.0, Y), false, World(Cracks), FVector2D::ZeroVector, Return);
	}
	const FCrackWorld Shut = World(Cracks, MakeArrayView(&Door, 1));
	TestTrue(TEXT("Over the crack"), Guard.Update(FVector2D(560.0, 0.0), false, Shut, FVector2D::ZeroVector, Return));
	TestTrue(TEXT("On this side of the door"), Return.X > 260.0 && Return.X < 500.0 - Body + FCrackGuard::Tolerance);
	TestTrue(TEXT("Not stuck there"), IsNotStuck(Guard, Return, Shut));
	return true;
}

CENIZA_WORLD_TEST(FCrackNoMemoryTest, "CenizaYLuz.Logic.Crack.WithoutMemoryTheNearestEdge")
{
	const FBox2D Crack = Box(500.0, 0.0, 170.0, 1000.0);
	const FCrackWorld Ground = World(MakeArrayView(&Crack, 1));
	// A guard whose arrival point is of no use: it is over the crack itself.
	FCrackGuard Guard;
	Guard.Reset(FVector2D(500.0, 0.0));
	FVector2D Return;
	TestTrue(TEXT("Over it"), Guard.Update(FVector2D(620.0, 40.0), false, Ground, FVector2D(-999.0, 0.0), Return));
	TestTrue(TEXT("The near side"), Return.X > 670.0 + Body && Return.X < 800.0);
	TestEqual(TEXT("Straight out"), Return.Y, 40.0);
	TestTrue(TEXT("Not stuck there"), IsNotStuck(Guard, Return, Ground));
	return true;
}

CENIZA_WORLD_TEST(FCrackFallbackTest, "CenizaYLuz.Logic.Crack.TheArrivalPointWhenNothingElseServes")
{
	const FBox2D Crack = Box(0.0, 0.0, 300.0, 300.0);
	// Walls right against the crack on every side.
	const FBox2D Walls[] = {
		Box(-360.0, 0.0, 60.0, 500.0), Box(360.0, 0.0, 60.0, 500.0), Box(0.0, -360.0, 500.0, 60.0), Box(0.0, 360.0, 500.0, 60.0)};
	FCrackGuard Guard;
	Guard.Reset(FVector2D(0.0, 0.0));
	FVector2D Return;
	const FVector2D Entry(-2000.0, 0.0);
	TestTrue(TEXT("Over it"), Guard.Update(FVector2D(10.0, 10.0), false, World(MakeArrayView(&Crack, 1), Walls), Entry, Return));
	TestTrue(TEXT("The arrival point"), Return == Entry);
	const double NaN = std::numeric_limits<double>::quiet_NaN();
	TestTrue(TEXT("A place that is not a number is also brought back"),
		Guard.Update(FVector2D(NaN, 0.0), false, World(MakeArrayView(&Crack, 1)), Entry, Return) && Return == Entry);
	return true;
}

CENIZA_WORLD_TEST(FCrackMarginTest, "CenizaYLuz.Logic.Crack.TheVeryEdgeIsNotRemembered")
{
	const FBox2D Crack = Box(500.0, 0.0, 170.0, 1000.0);
	const FCrackWorld Ground = World(MakeArrayView(&Crack, 1));
	FCrackGuard Guard;
	Guard.Reset(FVector2D::ZeroVector);
	FVector2D Return;
	Guard.Update(FVector2D(100.0, 0.0), false, Ground, FVector2D::ZeroVector, Return);
	// Standing 45 cm from the crack: allowed, but too close to be sent back to.
	TestFalse(TEXT("Allowed"), Guard.Update(FVector2D(285.0, 0.0), false, Ground, FVector2D::ZeroVector, Return));
	TestFalse(TEXT("A hair over is forgiven"), Guard.Update(FVector2D(294.0, 0.0), false, Ground, FVector2D::ZeroVector, Return));
	Guard.Update(FVector2D(400.0, 0.0), false, Ground, FVector2D::ZeroVector, Return);
	TestEqual(TEXT("Back to the safe one"), Return.X, 100.0);
	return true;
}

CENIZA_WORLD_TEST(FCrackSeveralTest, "CenizaYLuz.Logic.Crack.SeveralCracksAndWallsNeverTrap")
{
	const FBox2D Cracks[] = {Box(300.0, 0.0, 80.0, 600.0), Box(700.0, 0.0, 80.0, 600.0), Box(500.0, 300.0, 500.0, 80.0)};
	const FBox2D Walls[] = {Box(500.0, -200.0, 20.0, 100.0), Box(1100.0, 0.0, 20.0, 700.0)};
	const FCrackWorld Ground = World(Cracks, Walls);
	FRng Rng(77);
	FCrackGuard Guard;
	Guard.Reset(FVector2D::ZeroVector);
	FVector2D Position = FVector2D::ZeroVector;
	FVector2D Return;
	int32 Returns = 0;
	for (int32 Step = 0; Step < 3000; ++Step)
	{
		// Mostly walking about, now and then a shove anywhere inside the walls.
		const bool bShove = Rng.NextInt(0, 9) == 0;
		const FVector2D Next = bShove
								   ? FVector2D(Rng.NextInt(-200, 1000), Rng.NextInt(-600, 600))
								   : BlockWalkAtCracks(Position, Position + FVector2D(Rng.NextInt(-40, 40), Rng.NextInt(-40, 40)), Ground);
		if (bShove && CircleOverlapsAny(Next, Body, Walls))
		{
			continue;
		}
		Position = Next;
		if (Guard.Update(Position, false, Ground, FVector2D::ZeroVector, Return))
		{
			++Returns;
			Position = Return;
			if (!IsNotStuck(Guard, Position, Ground))
			{
				AddError(FString::Printf(TEXT("Stuck at %s"), *Position.ToString()));
				return false;
			}
		}
	}
	TestTrue(TEXT("It happened many times"), Returns > 50);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
