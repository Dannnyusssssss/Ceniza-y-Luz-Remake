#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaWorldTest;

CENIZA_WORLD_TEST(FInventoryAddLimitTest, "CenizaYLuz.Logic.Inventory.AddStopsAtMaxCount")
{
	const FItemDef Potion = Item(TEXT("Potion"), EItemType::Potion, 5);
	FInventory Inventory;
	TestEqual(TEXT("All fit"), Inventory.Add(Potion, 3), 3);
	TestEqual(TEXT("Only the room left goes in"), Inventory.Add(Potion, 4), 2);
	TestEqual(TEXT("Full"), Inventory.Add(Potion, 1), 0);
	TestEqual(TEXT("Count"), Inventory.Count(TEXT("Potion")), 5);
	TestEqual(TEXT("Negative amounts add nothing"), Inventory.Add(Potion, -2), 0);
	return true;
}

CENIZA_WORLD_TEST(FInventoryRemoveTest, "CenizaYLuz.Logic.Inventory.RemoveNeedsEnough")
{
	const FItemDef Potion = Item(TEXT("Potion"), EItemType::Potion, 5);
	FInventory Inventory;
	Inventory.Add(Potion, 2);
	TestFalse(TEXT("Not that many"), Inventory.Remove(TEXT("Potion"), 3));
	TestEqual(TEXT("Nothing changed"), Inventory.Count(TEXT("Potion")), 2);
	TestFalse(TEXT("Removing nothing is not a removal"), Inventory.Remove(TEXT("Potion"), 0));
	TestTrue(TEXT("All of them"), Inventory.Remove(TEXT("Potion"), 2));
	TestEqual(TEXT("Empty entries disappear"), Inventory.GetCounts().Num(), 0);
	TestFalse(TEXT("Nothing left"), Inventory.Remove(TEXT("Potion")));
	return true;
}

CENIZA_WORLD_TEST(FInventorySetClampTest, "CenizaYLuz.Logic.Inventory.SetKeepsLimits")
{
	const FItemDef Temple = Item(TEXT("Temple"), EItemType::Temple, 5);
	const FItemDef Key = Item(TEXT("Key"), EItemType::Key, 1);
	FInventory Inventory;
	Inventory.Set(Temple, 0);
	TestEqual(TEXT("The Blade is never below temple 1"), Inventory.Count(TEXT("Temple")), 1);
	Inventory.Set(Temple, 99);
	TestEqual(TEXT("Nor above the top"), Inventory.Count(TEXT("Temple")), 5);
	Inventory.Set(Key, -3);
	TestEqual(TEXT("Negative becomes none"), Inventory.Count(TEXT("Key")), 0);
	return true;
}

CENIZA_WORLD_TEST(FInventorySparksTest, "CenizaYLuz.Logic.Inventory.SparksStayInRange")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TestEqual(TEXT("A new game has none"), GetSparks(Progress, Catalog), 0);
	TestEqual(TEXT("Added"), AddSparks(Progress, Catalog, 40), 40);
	TestEqual(TEXT("Never below zero"), AddSparks(Progress, Catalog, -100), -40);
	TestEqual(TEXT("Never above MaxCount"), AddSparks(Progress, Catalog, MAX_int32), 1000);
	TestEqual(TEXT("At the limit"), GetSparks(Progress, Catalog), 1000);
	return true;
}

CENIZA_WORLD_TEST(FInventoryItemTypeTest, "CenizaYLuz.Logic.Inventory.ItemTypeNames")
{
	EItemType Type = EItemType::Currency;
	TestTrue(TEXT("Key"), ParseItemType(TEXT("Key"), Type));
	TestTrue(TEXT("Is a key"), Type == EItemType::Key);
	TestTrue(TEXT("HeartFragment"), ParseItemType(TEXT("HeartFragment"), Type));
	TestFalse(TEXT("Case matters"), ParseItemType(TEXT("key"), Type));
	TestFalse(TEXT("Unknown"), ParseItemType(TEXT("Weapon"), Type));
	return true;
}

CENIZA_WORLD_TEST(FProgressNewGameTest, "CenizaYLuz.Logic.Progress.NewGame")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FProgress Progress = NewProgress(Catalog, TEXT("Ciro"));
	TestTrue(TEXT("Character"), Progress.Character == FName(TEXT("Ciro")));
	TestTrue(TEXT("Start place"), Progress.Place == FPlace{TEXT("Village"), TEXT("Start")});
	TestTrue(TEXT("No beacon yet"), Progress.Beacon.IsNone());
	TestEqual(TEXT("Full life"), Progress.Quarters, 16);
	TestEqual(TEXT("Temple 1"), TempleLevel(Progress, Catalog), 1);
	TestTrue(TEXT("Nothing opened or solved"),
		Progress.Chests.IsEmpty() && Progress.Gates.IsEmpty() && Progress.Puzzles.IsEmpty() && Progress.Flags.IsEmpty());
	return true;
}

CENIZA_WORLD_TEST(FProgressTempleTest, "CenizaYLuz.Logic.Progress.TempleDamageAndTalisman")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TestEqual(TEXT("Level 1 does normal damage"), TempleDamageFactor(Progress, Catalog), 1.0);
	Progress.Inventory.Set(*Catalog.FindItem(TEXT("Temple")), 4);
	TestEqual(TEXT("Level 4"), TempleDamageFactor(Progress, Catalog), 1.75);
	TestEqual(TEXT("No Talisman, normal wait"), DodgeCooldownFactor(Progress, Catalog), 1.0);
	Progress.Inventory.Set(*Catalog.FindItem(TEXT("Talisman")), 1);
	TestEqual(TEXT("Carried but not worn: nothing"), DodgeCooldownFactor(Progress, Catalog), 1.0);
	TestTrue(TEXT("Worn"), EquipTalisman(Progress, Catalog, TEXT("Talisman")) == ETalismanResult::Ok);
	TestEqual(TEXT("The Talisman shortens the wait"), DodgeCooldownFactor(Progress, Catalog), 0.75);
	return true;
}

CENIZA_WORLD_TEST(FProgressHeartsTest, "CenizaYLuz.Logic.Progress.FourFragmentsMakeAHeart")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	const FItemDef& Fragment = *Catalog.FindItem(TEXT("HeartFragment"));
	Progress.Inventory.Set(Fragment, 3);
	TestEqual(TEXT("Three are not enough"), MaxHearts(Progress, Catalog), 4);
	Progress.Inventory.Set(Fragment, 4);
	TestEqual(TEXT("The fourth completes it"), MaxHearts(Progress, Catalog), 5);
	TestEqual(TEXT("In quarters"), MaxQuarters(Progress, Catalog), 20);
	Progress.Inventory.Set(Fragment, 99);
	TestEqual(TEXT("Never above the limit"), MaxHearts(Progress, Catalog), 6);
	return true;
}

CENIZA_WORLD_TEST(FProgressHealthSyncTest, "CenizaYLuz.Logic.Progress.HealthGoesBothWays")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	Progress.Quarters = 7;
	FPlayerHealth Health;
	RestoreHealth(Progress, Catalog, Health);
	TestEqual(TEXT("Life of the save"), Health.GetQuarters(), 7);
	TestEqual(TEXT("Hearts of the save"), Health.GetMaxQuarters(), 16);
	TArray<FLogicEvent> Events;
	Health.Heal(2, 0, Events);
	SyncHealth(Progress, Health);
	TestEqual(TEXT("Back into the progress"), Progress.Quarters, 9);
	Health.Restore(Catalog.Health, 4, 0);
	TestEqual(TEXT("A loaded game is never already fallen"), Health.GetQuarters(), 1);
	TestFalse(TEXT("Alive"), Health.IsDefeated());
	Health.Restore(Catalog.Health, 50, 500);
	TestEqual(TEXT("Hearts are capped"), Health.GetMaxQuarters(), 24);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
