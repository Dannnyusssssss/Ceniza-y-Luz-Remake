#include "CenizaTravelRules.h"
#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaWorldTest;

namespace
{
	FBox2D Around(double X, double Y, double HalfX, double HalfY)
	{
		return FBox2D(FVector2D(X - HalfX, Y - HalfY), FVector2D(X + HalfX, Y + HalfY));
	}

	/** The made-up world with an exit at the north of the village, behind the gate of the Blade. */
	FGameCatalog TravelCatalog()
	{
		FGameCatalog Catalog = MakeCatalog();
		Catalog.Zones[0].Bounds = Around(0.0, 0.0, 2600.0, 2800.0);
		Catalog.Zones[0].EntryPositions = {FVector2D(-1600.0, 0.0), FVector2D(2150.0, 0.0), FVector2D(-450.0, 0.0)};
		Catalog.Gates[0].Area = Around(2500.0, 0.0, 45.0, 240.0);
		FExitDef Exit;
		Exit.Id = TEXT("E.ToWoods");
		Exit.Zone = TEXT("Village");
		Exit.ToZone = TEXT("Woods");
		Exit.ToEntry = TEXT("FromVillage");
		Exit.Area = Around(2560.0, 0.0, 50.0, 240.0);
		Catalog.Exits = {Exit};
		return Catalog;
	}
} // namespace

CENIZA_WORLD_TEST(FTravelHeadingTest, "CenizaYLuz.Logic.Travel.OutwardThroughTheExit")
{
	const FBox2D Zone = Around(0.0, 0.0, 4000.0, 3600.0);
	TestEqual(TEXT("North"), ExitHeading(Zone, Around(3950.0, 0.0, 50.0, 360.0)), FVector2D(1.0, 0.0));
	TestEqual(TEXT("South"), ExitHeading(Zone, Around(-3940.0, 0.0, 60.0, 360.0)), FVector2D(-1.0, 0.0));
	TestEqual(TEXT("East"), ExitHeading(Zone, Around(0.0, 3500.0, 300.0, 50.0)), FVector2D(0.0, 1.0));
	TestEqual(TEXT("West"), ExitHeading(Zone, Around(0.0, -3500.0, 300.0, 50.0)), FVector2D(0.0, -1.0));
	TestTrue(TEXT("Unknown shape"), ExitHeading(FBox2D(ForceInit), Around(0.0, 0.0, 1.0, 1.0)).IsZero());
	return true;
}

CENIZA_WORLD_TEST(FTravelWalkTest, "CenizaYLuz.Logic.Travel.TheWalkStopsBeforeWhatIsNotSafe")
{
	TestEqual(TEXT("All of it"), SafeWalkDistance(160.0, 25.0, [](double) { return true; }), 160.0);
	TestEqual(TEXT("Up to the wall"), SafeWalkDistance(160.0, 25.0, [](double At) { return At <= 110.0; }), 100.0);
	TestEqual(TEXT("Nowhere"), SafeWalkDistance(160.0, 25.0, [](double) { return false; }), 0.0);
	TestEqual(TEXT("No length"), SafeWalkDistance(-5.0, 25.0, [](double) { return true; }), 0.0);
	TestEqual(TEXT("No step"), SafeWalkDistance(160.0, 0.0, [](double) { return true; }), 0.0);
	// A gap further on does not count: the walk ends at the first place that is not safe.
	TestEqual(TEXT("Stops at the first gap"), SafeWalkDistance(160.0, 25.0, [](double At) { return At < 60.0 || At > 90.0; }), 50.0);
	return true;
}

CENIZA_WORLD_TEST(FTravelExitOpenTest, "CenizaYLuz.Logic.Travel.AnExitBehindAClosedGateSaysNothing")
{
	const FGameCatalog Catalog = TravelCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	const FExitDef& Exit = Catalog.Exits[0];
	TestFalse(TEXT("Gate closed"), IsExitOpen(Progress, Catalog, Exit));
	TestNull(TEXT("No hint"), FindExitNear(Progress, Catalog, TEXT("Village"), FVector2D(2300.0, 0.0), ExitHintRange));

	Progress.Gates.Add(Catalog.Gates[0].Id);
	TestTrue(TEXT("Gate open"), IsExitOpen(Progress, Catalog, Exit));
	TestNotNull(TEXT("Within 4 m"), FindExitNear(Progress, Catalog, TEXT("Village"), FVector2D(2110.0, 0.0), ExitHintRange));
	TestNull(TEXT("Further"), FindExitNear(Progress, Catalog, TEXT("Village"), FVector2D(2100.0, 0.0), ExitHintRange));
	TestNull(TEXT("Another zone"), FindExitNear(Progress, Catalog, TEXT("Woods"), FVector2D(2500.0, 0.0), ExitHintRange));
	return true;
}

CENIZA_WORLD_TEST(FTravelReturnTest, "CenizaYLuz.Logic.Travel.AFailureReturnsBesideTheExit")
{
	const FGameCatalog Catalog = TravelCatalog();
	FPlace Place;
	TestTrue(TEXT("Found"), NearestArrival(Catalog, TEXT("Village"), Catalog.Exits[0].Area.GetCenter(), Place));
	TestEqual(TEXT("Zone"), Place.Zone, FName(TEXT("Village")));
	TestEqual(TEXT("The arrival point by that exit"), Place.Entry, FName(TEXT("FromWoods")));
	TestTrue(TEXT("Without positions, the first one"), NearestArrival(Catalog, TEXT("Woods"), FVector2D::ZeroVector, Place));
	TestEqual(TEXT("First"), Place.Entry, FName(TEXT("FromVillage")));
	TestFalse(TEXT("No such zone"), NearestArrival(Catalog, TEXT("Nowhere"), FVector2D::ZeroVector, Place));
	return true;
}

#endif
