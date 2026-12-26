#include "CenizaAbilityTestWorld.h"
#include "CenizaGeometry.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

CENIZA_WORLD_TEST(FGeometryBadBoxTest, "CenizaYLuz.Logic.Geometry.BadBoxesAreIgnored")
{
	const double NaN = std::numeric_limits<double>::quiet_NaN();
	TestFalse(TEXT("NaN centre"), IsUsableBox(MakeBox(FVector2D(NaN, 0.0), 10.0, 10.0)));
	TestFalse(TEXT("Negative half"), IsUsableBox(MakeBox(FVector2D::ZeroVector, -1.0, 10.0)));
	TestFalse(TEXT("Infinite half"), IsUsableBox(MakeBox(FVector2D::ZeroVector, std::numeric_limits<double>::infinity(), 10.0)));
	TestFalse(TEXT("Unset box"), IsUsableBox(FBox2D(ForceInit)));
	const FBox2D Bad(ForceInit);
	TestFalse(TEXT("Never overlaps"), CircleOverlapsAny(FVector2D::ZeroVector, 1000.0, MakeArrayView(&Bad, 1)));
	TestFalse(TEXT("Never blocks"), IsLineBlocked(FVector2D(-100.0, 0.0), FVector2D(100.0, 0.0), MakeArrayView(&Bad, 1)));
	return true;
}

CENIZA_WORLD_TEST(FGeometryDistanceTest, "CenizaYLuz.Logic.Geometry.DistanceAndOverlap")
{
	const FBox2D Square = Box(0.0, 0.0, 100.0, 100.0);
	TestEqual(TEXT("Inside"), DistanceToBox(FVector2D(10.0, 10.0), Square), 0.0);
	TestEqual(TEXT("From a side"), DistanceToBox(FVector2D(150.0, 0.0), Square), 50.0);
	TestEqual(TEXT("From a corner"), DistanceToBox(FVector2D(130.0, 140.0), Square), 50.0);
	TestFalse(TEXT("Touching is not overlapping"), CircleOverlapsBox(FVector2D(140.0, 0.0), 40.0, Square));
	TestTrue(TEXT("Overlapping"), CircleOverlapsBox(FVector2D(139.0, 0.0), 40.0, Square));
	// The corner is round: a circle at 45 degrees does not reach it though its box would.
	TestFalse(TEXT("Past the corner"), CircleOverlapsBox(FVector2D(130.0, 130.0), 40.0, Square));
	return true;
}

CENIZA_WORLD_TEST(FGeometryRayTest, "CenizaYLuz.Logic.Geometry.RayAgainstRoundedBoxAndCircle")
{
	FRaySpan Span;
	const FBox2D Square = Box(0.0, 0.0, 100.0, 100.0);
	TestTrue(TEXT("Hits a side"), RaySpanBox(FVector2D(-500.0, 0.0), FVector2D(1.0, 0.0), Square, 40.0, Span));
	TestEqual(TEXT("Enters a radius short of it"), Span.Enter, 360.0, 1.0e-6);
	TestEqual(TEXT("Leaves a radius past it"), Span.Exit, 640.0, 1.0e-6);
	TestFalse(TEXT("Passes beside"), RaySpanBox(FVector2D(-500.0, 141.0), FVector2D(1.0, 0.0), Square, 40.0, Span));
	TestTrue(TEXT("Clips the rounded corner"), RaySpanBox(FVector2D(-500.0, 120.0), FVector2D(1.0, 0.0), Square, 40.0, Span));
	TestEqual(TEXT("On the arc"), Span.Enter, 500.0 - 100.0 - FMath::Sqrt(40.0 * 40.0 - 20.0 * 20.0), 1.0e-6);
	TestTrue(TEXT("Behind has negative distances"), RaySpanBox(FVector2D(500.0, 0.0), FVector2D(1.0, 0.0), Square, 40.0, Span));
	TestTrue(TEXT("All behind"), Span.Exit < 0.0);
	TestTrue(TEXT("Circle"), RaySpanCircle(FVector2D(-300.0, 0.0), FVector2D(1.0, 0.0), FVector2D::ZeroVector, 100.0, Span));
	TestEqual(TEXT("Circle enter"), Span.Enter, 200.0, 1.0e-6);
	TestFalse(TEXT("Circle missed"), RaySpanCircle(FVector2D(-300.0, 101.0), FVector2D(1.0, 0.0), FVector2D::ZeroVector, 100.0, Span));
	return true;
}

CENIZA_WORLD_TEST(FGeometryThinWallTest, "CenizaYLuz.Logic.Geometry.ThinWallBlocksAnyLength")
{
	const FBox2D Sheet = Box(0.0, 0.0, 0.05, 500.0);
	const TConstArrayView<FBox2D> Walls(&Sheet, 1);
	TestTrue(TEXT("Short line"), IsLineBlocked(FVector2D(-1.0, 0.0), FVector2D(1.0, 0.0), Walls));
	TestTrue(TEXT("Huge line"), IsLineBlocked(FVector2D(-1.0e6, 3.0), FVector2D(1.0e6, -3.0), Walls));
	TestFalse(TEXT("Beside it"), IsLineBlocked(FVector2D(-100.0, 600.0), FVector2D(100.0, 600.0), Walls));
	TestFalse(TEXT("Short of it"), IsLineBlocked(FVector2D(-100.0, 0.0), FVector2D(-1.0, 0.0), Walls));
	TestTrue(TEXT("Wide line catches its end"), IsLineBlocked(FVector2D(-100.0, 520.0), FVector2D(100.0, 520.0), Walls, 30.0));
	TestEqual(TEXT("Segment distance"), DistanceToSegment(FVector2D(0.0, 30.0), FVector2D(-100.0, 0.0), FVector2D(100.0, 0.0)), 30.0);
	TestEqual(TEXT("Past the end"), DistanceToSegment(FVector2D(130.0, 40.0), FVector2D(-100.0, 0.0), FVector2D(100.0, 0.0)), 50.0);
	return true;
}

CENIZA_WORLD_TEST(FGeometryKeepCircleOutTest, "CenizaYLuz.Logic.Geometry.KeepCircleOut")
{
	const FBox2D Room = Box(0.0, 0.0, 500.0, 500.0);
	const FVector2D Speed(600.0, 120.0);
	const double Dt = 0.1;
	TestTrue(TEXT("Far away nothing changes"), KeepCircleOut(FVector2D(-900.0, 0.0), 95.0, Speed, Dt, Room) == Speed);
	TestTrue(TEXT("No room, nothing changes"), KeepCircleOut(FVector2D(-600.0, 0.0), 95.0, Speed, Dt, FBox2D(ForceInit)) == Speed);
	const FVector2D Slid = KeepCircleOut(FVector2D(-600.0, 0.0), 95.0, Speed, Dt, Room);
	TestTrue(TEXT("It slides along the side it would cross"), Slid == FVector2D(0.0, 120.0));
	const FVector2D Pushed = KeepCircleOut(FVector2D(-550.0, 0.0), 95.0, Speed, Dt, Room);
	TestTrue(TEXT("Already over the edge: no deeper"), Pushed == FVector2D(0.0, 120.0));
	const FVector2D Back(-300.0, 0.0);
	TestTrue(TEXT("Already over the edge: free to leave"), KeepCircleOut(FVector2D(-550.0, 0.0), 95.0, Back, Dt, Room) == Back);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
