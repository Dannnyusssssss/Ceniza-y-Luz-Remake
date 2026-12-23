#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaWorldTest;

CENIZA_WORLD_TEST(FChestOnceTest, "CenizaYLuz.Logic.Chests.OpenOnlyOnce")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	const FGrantResult First = OpenChest(Progress, Catalog, TEXT("C.Sparks"));
	TestTrue(TEXT("Opened"), First.Status == EChestStatus::Opened);
	TestEqual(TEXT("Its sparks"), First.Added, 25);
	TestTrue(TEXT("Remembered"), Progress.IsChestOpen(TEXT("C.Sparks")));
	const FGrantResult Again = OpenChest(Progress, Catalog, TEXT("C.Sparks"));
	TestTrue(TEXT("Second time"), Again.Status == EChestStatus::AlreadyOpen);
	TestEqual(TEXT("Nothing more"), GetSparks(Progress, Catalog), 25);
	TestEqual(TEXT("Listed once"), Progress.Chests.Num(), 1);
	return true;
}

CENIZA_WORLD_TEST(FChestUnknownTest, "CenizaYLuz.Logic.Chests.UnknownChestChangesNothing")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	const FProgress Before = Progress;
	TestTrue(TEXT("Unknown"), OpenChest(Progress, Catalog, TEXT("C.Nope")).Status == EChestStatus::Unknown);
	TestTrue(TEXT("Unchanged"), Progress == Before);
	return true;
}

CENIZA_WORLD_TEST(FChestTempleTest, "CenizaYLuz.Logic.Chests.TempleRaisesTheBlade")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	const FGrantResult Result = OpenChest(Progress, Catalog, TEXT("C.Temple"));
	TestEqual(TEXT("One level"), TempleLevel(Progress, Catalog), 2);
	TestEqual(TEXT("No sparks instead"), Result.SparksInstead, 0);
	return true;
}

CENIZA_WORLD_TEST(FChestTempleFullTest, "CenizaYLuz.Logic.Chests.FullTempleBecomesSparks")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	Progress.Inventory.Set(*Catalog.FindItem(TEXT("Temple")), 5);
	const FGrantResult Result = OpenChest(Progress, Catalog, TEXT("C.Temple"));
	TestEqual(TEXT("Nothing added"), Result.Added, 0);
	TestEqual(TEXT("Paid in sparks"), Result.SparksInstead, 50);
	TestEqual(TEXT("In the purse"), GetSparks(Progress, Catalog), 50);
	TestTrue(TEXT("The chest is spent"), Progress.IsChestOpen(TEXT("C.Temple")));
	return true;
}

CENIZA_WORLD_TEST(FChestPotionOverflowTest, "CenizaYLuz.Logic.Chests.PotionsThatDoNotFitArePaid")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	Progress.Inventory.Set(*Catalog.FindItem(TEXT("Potion")), 4);
	const FGrantResult Result = OpenChest(Progress, Catalog, TEXT("C.Potion"));
	TestEqual(TEXT("One fits"), Result.Added, 1);
	TestEqual(TEXT("The other at selling price"), Result.SparksInstead, 15);
	TestEqual(TEXT("Five carried"), CountOf(Progress, TEXT("Potion")), 5);
	return true;
}

CENIZA_WORLD_TEST(FChestHeartTest, "CenizaYLuz.Logic.Chests.FourthFragmentFillsANewHeart")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	Progress.Inventory.Set(*Catalog.FindItem(TEXT("HeartFragment")), 3);
	Progress.Quarters = 2;
	const FGrantResult Result = OpenChest(Progress, Catalog, TEXT("C.Fragment"));
	TestTrue(TEXT("Heart gained"), Result.bHeartGained);
	TestEqual(TEXT("Life is full again"), Progress.Quarters, 20);
	return true;
}

CENIZA_WORLD_TEST(FChestFragmentTest, "CenizaYLuz.Logic.Chests.LoneFragmentDoesNotHeal")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	Progress.Quarters = 2;
	const FGrantResult Result = OpenChest(Progress, Catalog, TEXT("C.Fragment"));
	TestFalse(TEXT("No heart yet"), Result.bHeartGained);
	TestEqual(TEXT("Life as it was"), Progress.Quarters, 2);
	TestEqual(TEXT("Fragment kept"), CountOf(Progress, TEXT("HeartFragment")), 1);
	return true;
}

CENIZA_WORLD_TEST(FChestKeyTest, "CenizaYLuz.Logic.Chests.KeyIsKeptOnce")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	OpenChest(Progress, Catalog, TEXT("C.Key"));
	TestEqual(TEXT("Carried"), CountOf(Progress, TEXT("KeyClaro")), 1);
	const FGrantResult Extra = GrantItem(Progress, Catalog, TEXT("KeyClaro"), 1);
	TestEqual(TEXT("No second copy"), Extra.Added, 0);
	TestEqual(TEXT("And no sparks for a key"), Extra.SparksInstead, 0);
	return true;
}

CENIZA_WORLD_TEST(FChestGrantInvalidTest, "CenizaYLuz.Logic.Chests.BadGrantsAreRefused")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	const FProgress Before = Progress;
	TestTrue(TEXT("Unknown item"), GrantItem(Progress, Catalog, TEXT("Nope"), 1).Status == EChestStatus::Unknown);
	TestTrue(TEXT("Zero"), GrantItem(Progress, Catalog, TEXT("Sparks"), 0).Status == EChestStatus::Unknown);
	TestTrue(TEXT("Negative"), GrantItem(Progress, Catalog, TEXT("Potion"), -1).Status == EChestStatus::Unknown);
	TestTrue(TEXT("Unchanged"), Progress == Before);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
