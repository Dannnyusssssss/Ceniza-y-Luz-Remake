#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaWorldTest;

CENIZA_WORLD_TEST(FShopBuyTest, "CenizaYLuz.Logic.Shop.BuyTakesSparksAndGivesTheItem")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Rich(Catalog, 100);
	TestTrue(TEXT("Bought"), Buy(Progress, Catalog, TEXT("Oren.Potion")) == EShopStatus::Ok);
	TestEqual(TEXT("Paid"), GetSparks(Progress, Catalog), 70);
	TestEqual(TEXT("Got it"), CountOf(Progress, TEXT("Potion")), 1);
	TestTrue(TEXT("Unlimited stock is not tracked"), Progress.Purchases.IsEmpty());
	return true;
}

CENIZA_WORLD_TEST(FShopPoorTest, "CenizaYLuz.Logic.Shop.NoSparksNoSale")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Rich(Catalog, 29);
	const FProgress Before = Progress;
	TestTrue(TEXT("Refused"), Buy(Progress, Catalog, TEXT("Oren.Potion")) == EShopStatus::NotEnoughSparks);
	TestTrue(TEXT("Nothing changes"), Progress == Before);
	AddSparks(Progress, Catalog, 1);
	TestTrue(TEXT("Exactly the price is enough"), Buy(Progress, Catalog, TEXT("Oren.Potion")) == EShopStatus::Ok);
	TestEqual(TEXT("Empty purse"), GetSparks(Progress, Catalog), 0);
	return true;
}

CENIZA_WORLD_TEST(FShopLimitTest, "CenizaYLuz.Logic.Shop.NoMoreThanCanBeCarried")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Rich(Catalog);
	for (int32 Index = 0; Index < 5; ++Index)
	{
		TestTrue(TEXT("Room"), Buy(Progress, Catalog, TEXT("Oren.Potion")) == EShopStatus::Ok);
	}
	TestTrue(TEXT("Full"), Buy(Progress, Catalog, TEXT("Oren.Potion")) == EShopStatus::Limit);
	TestEqual(TEXT("Five paid"), GetSparks(Progress, Catalog), 850);
	return true;
}

CENIZA_WORLD_TEST(FShopTempleOrderTest, "CenizaYLuz.Logic.Shop.TempleGoesLevelByLevel")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Rich(Catalog);
	TestTrue(TEXT("Level 3 is locked"), Buy(Progress, Catalog, TEXT("Oren.Temple3")) == EShopStatus::Locked);
	TestTrue(TEXT("Level 2"), Buy(Progress, Catalog, TEXT("Oren.Temple2")) == EShopStatus::Ok);
	TestTrue(TEXT("Level 2 is gone"), Buy(Progress, Catalog, TEXT("Oren.Temple2")) == EShopStatus::SoldOut);
	TestTrue(TEXT("Level 3"), Buy(Progress, Catalog, TEXT("Oren.Temple3")) == EShopStatus::Ok);
	TestEqual(TEXT("Blade at 3"), TempleLevel(Progress, Catalog), 3);
	TestEqual(TEXT("60 + 120 paid"), GetSparks(Progress, Catalog), 820);
	return true;
}

CENIZA_WORLD_TEST(FShopTempleFromChestTest, "CenizaYLuz.Logic.Shop.TempleFromAChestSkipsThatLevel")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Rich(Catalog);
	OpenChest(Progress, Catalog, TEXT("C.Temple"));
	TestTrue(TEXT("Level 2 no longer sold"), OfferFor(Progress, Catalog, TEXT("Oren.Temple2")).Status == EShopStatus::SoldOut);
	TestTrue(TEXT("Level 3 is next"), OfferFor(Progress, Catalog, TEXT("Oren.Temple3")).Status == EShopStatus::Ok);
	return true;
}

CENIZA_WORLD_TEST(FShopTalismanTest, "CenizaYLuz.Logic.Shop.TalismanIsSoldOnce")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Rich(Catalog);
	TestTrue(TEXT("Bought"), Buy(Progress, Catalog, TEXT("Oren.Talisman")) == EShopStatus::Ok);
	TestTrue(TEXT("Sold out"), Buy(Progress, Catalog, TEXT("Oren.Talisman")) == EShopStatus::SoldOut);
	TestTrue(TEXT("Sold out because it is already owned"), OfferFor(Progress, Catalog, TEXT("Oren.Talisman")).bOwned);
	TestEqual(TEXT("Paid once"), GetSparks(Progress, Catalog), 850);
	TestEqual(TEXT("Purchase remembered"), Progress.Purchases.FindRef(TEXT("Oren.Talisman")), 1);
	return true;
}

CENIZA_WORLD_TEST(FShopStockTest, "CenizaYLuz.Logic.Shop.LimitedStockRunsOut")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Rich(Catalog);
	TestTrue(TEXT("First"), Buy(Progress, Catalog, TEXT("Peddler.Potion")) == EShopStatus::Ok);
	TestTrue(TEXT("Second"), Buy(Progress, Catalog, TEXT("Peddler.Potion")) == EShopStatus::Ok);
	TestTrue(TEXT("No third"), Buy(Progress, Catalog, TEXT("Peddler.Potion")) == EShopStatus::SoldOut);
	Progress.Inventory.Remove(TEXT("Potion"), 2);
	TestTrue(TEXT("Drinking them does not restock"), Buy(Progress, Catalog, TEXT("Peddler.Potion")) == EShopStatus::SoldOut);
	TestFalse(TEXT("Gone from the stall, not because of what is carried"), OfferFor(Progress, Catalog, TEXT("Peddler.Potion")).bOwned);
	return true;
}

CENIZA_WORLD_TEST(FShopListTest, "CenizaYLuz.Logic.Shop.ListShowsOnlyTheNextTemple")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Rich(Catalog);
	TArray<FShopOffer> Offers;
	ListOffers(Progress, Catalog, TEXT("Oren"), Offers);
	TestEqual(TEXT("Potion, temple, talisman"), Offers.Num(), 3);
	TestTrue(TEXT("In order"), Offers[0].Entry == FName(TEXT("Oren.Potion")) && Offers[1].Entry == FName(TEXT("Oren.Temple2")) &&
								   Offers[2].Entry == FName(TEXT("Oren.Talisman")));
	Progress.Inventory.Set(*Catalog.FindItem(TEXT("Temple")), 5);
	ListOffers(Progress, Catalog, TEXT("Oren"), Offers);
	TestEqual(TEXT("Still three rows"), Offers.Num(), 3);
	TestTrue(
		TEXT("Last temple shown as sold out"), Offers[1].Entry == FName(TEXT("Oren.Temple5")) && Offers[1].Status == EShopStatus::SoldOut);
	ListOffers(Progress, Catalog, TEXT("Nobody"), Offers);
	TestEqual(TEXT("Unknown merchant sells nothing"), Offers.Num(), 0);
	return true;
}

CENIZA_WORLD_TEST(FShopUnknownTest, "CenizaYLuz.Logic.Shop.UnknownRowIsRefused")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Rich(Catalog);
	const FProgress Before = Progress;
	TestTrue(TEXT("Unknown"), Buy(Progress, Catalog, TEXT("Oren.Nope")) == EShopStatus::Unknown);
	TestTrue(TEXT("Unchanged"), Progress == Before);
	return true;
}

CENIZA_WORLD_TEST(FShopSellTest, "CenizaYLuz.Logic.Shop.SellsBackAtHalfPrice")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TestEqual(TEXT("Half of 30"), SellPrice(Catalog, TEXT("Potion")), 15);
	TestFalse(TEXT("None to sell"), Sell(Progress, Catalog, TEXT("Potion")));
	Progress.Inventory.Set(*Catalog.FindItem(TEXT("Potion")), 2);
	TestTrue(TEXT("Sold"), Sell(Progress, Catalog, TEXT("Potion")));
	TestEqual(TEXT("One left"), CountOf(Progress, TEXT("Potion")), 1);
	TestEqual(TEXT("Paid"), GetSparks(Progress, Catalog), 15);
	return true;
}

CENIZA_WORLD_TEST(FShopNotSellableTest, "CenizaYLuz.Logic.Shop.OnlySellableItemsAreBought")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Rich(Catalog);
	Buy(Progress, Catalog, TEXT("Oren.Talisman"));
	TestEqual(TEXT("No price for the Talisman"), SellPrice(Catalog, TEXT("Talisman")), 0);
	TestFalse(TEXT("Not bought back"), Sell(Progress, Catalog, TEXT("Talisman")));
	TestFalse(TEXT("Sparks are not sold"), Sell(Progress, Catalog, TEXT("Sparks")));
	TestEqual(TEXT("Still carried"), CountOf(Progress, TEXT("Talisman")), 1);
	return true;
}

CENIZA_WORLD_TEST(FPotionUseTest, "CenizaYLuz.Logic.Shop.PotionHealsAndIsUsedUp")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	Progress.Inventory.Set(*Catalog.FindItem(TEXT("Potion")), 2);
	Progress.Quarters = 3;
	FPlayerHealth Health;
	RestoreHealth(Progress, Catalog, Health);
	TArray<FLogicEvent> Events;
	TestTrue(TEXT("Drunk"), UsePotion(Progress, Catalog, Health, 7, Events));
	TestEqual(TEXT("Two hearts back"), Health.GetQuarters(), 11);
	TestEqual(TEXT("Progress follows"), Progress.Quarters, 11);
	TestEqual(TEXT("One used"), CountOf(Progress, TEXT("Potion")), 1);
	TestTrue(TEXT("Reported"), Events.Num() == 1 && Events[0].Type == ELogicEventType::PlayerHealed);
	return true;
}

CENIZA_WORLD_TEST(FPotionNotUsedTest, "CenizaYLuz.Logic.Shop.PotionIsNotWasted")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	FPlayerHealth Health;
	RestoreHealth(Progress, Catalog, Health);
	TArray<FLogicEvent> Events;
	TestFalse(TEXT("None carried"), UsePotion(Progress, Catalog, Health, 0, Events));
	Progress.Inventory.Set(*Catalog.FindItem(TEXT("Potion")), 1);
	TestFalse(TEXT("Life already full"), UsePotion(Progress, Catalog, Health, 0, Events));
	TestEqual(TEXT("Kept"), CountOf(Progress, TEXT("Potion")), 1);
	FPlayerBlow Blow;
	Blow.Quarters = 100.0;
	Health.TakeBlow(Blow, FHurtContext(), Catalog.Health, 0, Events);
	TestFalse(TEXT("Not after falling"), UsePotion(Progress, Catalog, Health, 0, Events));
	TestEqual(TEXT("Still kept"), CountOf(Progress, TEXT("Potion")), 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
