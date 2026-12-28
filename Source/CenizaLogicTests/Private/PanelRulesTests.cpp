#include "CenizaBag.h"
#include "CenizaPanelRules.h"
#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaWorldTest;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConfirmGuardTest, "CenizaYLuz.Logic.Panels.AQuickSecondPressDoesNotCount", CENIZA_LOGIC_TEST_FLAGS)
bool FConfirmGuardTest::RunTest(const FString& Parameters)
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Rich(Catalog, 100);
	FConfirmGuard Guard;
	// The question opens at 10 s; a double press lands on it.
	Guard.Arm(10.0);
	const auto Press = [&Guard, &Progress, &Catalog](double Now)
	{ return Guard.TryAccept(Now) && BuyUpTo(Progress, Catalog, TEXT("Oren.Potion"), 1) == 1; };
	TestFalse(TEXT("Too soon after opening"), Press(10.1));
	TestTrue(TEXT("Taken after the wait"), Press(10.3));
	TestFalse(TEXT("The second of a double press is not"), Press(10.31));
	TestFalse(TEXT("Nor a third"), Press(10.5));
	TestEqual(TEXT("Bought once"), CountOf(Progress, TEXT("Potion")), 1);
	TestEqual(TEXT("Paid once"), GetSparks(Progress, Catalog), 70);
	TestTrue(TEXT("Later it works again"), Press(11.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeathGuardTest, "CenizaYLuz.Logic.Panels.AHeldAttackDoesNotRetry", CENIZA_LOGIC_TEST_FLAGS)
bool FDeathGuardTest::RunTest(const FString& Parameters)
{
	FConfirmGuard Guard;
	Guard.Arm(20.0, UiDeathConfirmDelay);
	TestFalse(TEXT("The press that was on its way"), Guard.TryAccept(20.1));
	TestFalse(TEXT("Still too soon"), Guard.TryAccept(20.39));
	TestTrue(TEXT("Taken after 0.4 s"), Guard.TryAccept(20.41));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConfirmHintTest, "CenizaYLuz.Logic.Panels.TheHintDescribesTheFocusedRow", CENIZA_LOGIC_TEST_FLAGS)
bool FConfirmHintTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("An offer to buy"), GetShopConfirmHint(0, 3, false, true) == EConfirmHint::Buy);
	TestTrue(TEXT("Something to sell"), GetShopConfirmHint(2, 3, true, true) == EConfirmHint::Sell);
	TestTrue(TEXT("Nothing to do on one that cannot be dealt"), GetShopConfirmHint(1, 3, false, false) == EConfirmHint::None);
	// The row that leaves the shop is not an offer: it used to keep saying "buy".
	TestTrue(TEXT("Leaving the shop"), GetShopConfirmHint(3, 3, false, true) == EConfirmHint::Confirm);
	TestTrue(TEXT("Leaving, while selling"), GetShopConfirmHint(3, 3, true, false) == EConfirmHint::Confirm);
	TestTrue(TEXT("An empty shop: only the way out"), GetShopConfirmHint(0, 0, false, false) == EConfirmHint::Confirm);

	TestTrue(TEXT("A potion that can be drunk"), GetBagConfirmHint(0, 2, true) == EConfirmHint::Drink);
	TestTrue(TEXT("A thing with no use"), GetBagConfirmHint(1, 2, false) == EConfirmHint::None);
	TestTrue(TEXT("Closing the inventory"), GetBagConfirmHint(2, 2, false) == EConfirmHint::Confirm);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGridStepTest, "CenizaYLuz.Logic.Panels.GridDoesNotWrap", CENIZA_LOGIC_TEST_FLAGS)
bool FGridStepTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Five columns"), GetGridColumns(ETextSize::Normal), 5);
	TestEqual(TEXT("Four"), GetGridColumns(ETextSize::Large), 4);
	TestEqual(TEXT("Three"), GetGridColumns(ETextSize::ExtraLarge), 3);

	// Seven cells in three columns.
	TestEqual(TEXT("Right"), StepGrid(0, 7, 3, 1, 0), 1);
	TestEqual(TEXT("No wrap at the right edge"), StepGrid(2, 7, 3, 1, 0), 2);
	TestEqual(TEXT("No wrap at the left edge"), StepGrid(3, 7, 3, -1, 0), 3);
	TestEqual(TEXT("Down"), StepGrid(1, 7, 3, 0, 1), 4);
	TestEqual(TEXT("Down over a short last row"), StepGrid(5, 7, 3, 0, 1), 6);
	TestEqual(TEXT("Down out of the grid"), StepGrid(6, 7, 3, 0, 1), 7);
	TestEqual(TEXT("Up stays on the first row"), StepGrid(1, 7, 3, 0, -1), 1);
	TestEqual(TEXT("Up"), StepGrid(6, 7, 3, 0, -1), 3);
	TestEqual(TEXT("One cell: right stays"), StepGrid(0, 1, 5, 1, 0), 0);
	TestEqual(TEXT("One cell: down leaves"), StepGrid(0, 1, 5, 0, 1), 1);
	TestEqual(TEXT("No cells"), StepGrid(0, 0, 5, 0, 1), 0);
	return true;
}

CENIZA_WORLD_TEST(FBagListTest, "CenizaYLuz.Logic.Panels.BagShowsWhatThePlayerHas")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TArray<FBagCell> Cells;
	for (int32 Tab = 0; Tab < static_cast<int32>(EBagTab::Count); ++Tab)
	{
		ListBag(Progress, Catalog, static_cast<EBagTab>(Tab), Cells);
		TestEqual(TEXT("A new game has nothing to show"), Cells.Num(), 0);
	}

	Progress.Flags.Add(StoryFlags::BladeTaken);
	ListBag(Progress, Catalog, EBagTab::Gear, Cells);
	TestEqual(TEXT("One thing: the Blade"), Cells.Num(), 1);
	TestTrue(TEXT("At temple 1 of 5"), Cells[0].Kind == EBagKind::Blade && Cells[0].Count == 1 && Cells[0].Max == 5);

	Progress.Abilities.Add(AbilityIds::Pulse);
	Progress.Abilities.Add(AbilityIds::Dash);
	Progress.Inventory.Add(*Catalog.FindItem(ItemIds::Talisman), 1);
	ListBag(Progress, Catalog, EBagTab::Gear, Cells);
	TestEqual(TEXT("Everything equipped"), Cells.Num(), 4);

	Progress.Inventory.Add(*Catalog.FindItem(TEXT("Potion")), 99);
	Progress.Inventory.Add(*Catalog.FindItem(TEXT("HeartFragment")), 6);
	ListBag(Progress, Catalog, EBagTab::Things, Cells);
	TestEqual(TEXT("Potions and fragments"), Cells.Num(), 2);
	TestTrue(TEXT("The most potions"), Cells[0].Kind == EBagKind::Potion && Cells[0].Count == 5 && Cells[0].Max == 5);
	TestTrue(TEXT("The loose fragments"), Cells[1].Kind == EBagKind::Fragment && Cells[1].Count == 2 && Cells[1].Max == 4);

	Progress.Inventory.Add(*Catalog.FindItem(TEXT("KeyClaro")), 1);
	ListBag(Progress, Catalog, EBagTab::Keys, Cells);
	TestEqual(TEXT("The key"), Cells.Num(), 1);
	return true;
}

CENIZA_WORLD_TEST(FShopQuantityTest, "CenizaYLuz.Logic.Shop.QuantityFollowsTheSameRules")
{
	const FGameCatalog Catalog = MakeCatalog();
	TestEqual(TEXT("As many as fit"), CountBuyable(Rich(Catalog), Catalog, TEXT("Oren.Potion")), 5);
	TestEqual(TEXT("As many as can be paid"), CountBuyable(Rich(Catalog, 70), Catalog, TEXT("Oren.Potion")), 2);
	TestEqual(TEXT("None without the price"), CountBuyable(Rich(Catalog, 29), Catalog, TEXT("Oren.Potion")), 0);
	TestEqual(TEXT("A unique thing once"), CountBuyable(Rich(Catalog), Catalog, TEXT("Oren.Talisman")), 1);
	TestEqual(TEXT("The next temple once"), CountBuyable(Rich(Catalog), Catalog, TEXT("Oren.Temple2")), 1);

	FProgress Progress = Rich(Catalog, 100);
	TestEqual(TEXT("Buys what it can"), BuyUpTo(Progress, Catalog, TEXT("Oren.Potion"), 5), 3);
	TestEqual(TEXT("Paid for three"), GetSparks(Progress, Catalog), 10);
	TestEqual(TEXT("Sells what there is"), SellUpTo(Progress, Catalog, TEXT("Potion"), 9), 3);
	TestEqual(TEXT("Paid at the selling price"), GetSparks(Progress, Catalog), 55);
	TestEqual(TEXT("Nothing left to sell"), SellUpTo(Progress, Catalog, TEXT("Potion"), 1), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
