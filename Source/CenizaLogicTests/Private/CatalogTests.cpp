#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaWorldTest;

namespace
{
	/** The catalog must be refused after Break has damaged it. */
	template<typename TBreak>
	void ExpectRefused(FAutomationTestBase& Test, const TCHAR* Why, TBreak Break)
	{
		FGameCatalog Catalog = MakeCatalog();
		Break(Catalog);
		TArray<FString> Errors;
		Test.TestFalse(Why, ValidateCatalog(Catalog, Errors));
		Test.TestTrue(Why, !Errors.IsEmpty());
	}
} // namespace

CENIZA_WORLD_TEST(FCatalogValidTest, "CenizaYLuz.Logic.Catalog.TestWorldIsValid")
{
	TArray<FString> Errors;
	TestTrue(TEXT("Valid"), ValidateCatalog(MakeCatalog(), Errors));
	for (const FString& Error : Errors)
	{
		AddError(Error);
	}
	return true;
}

CENIZA_WORLD_TEST(FCatalogReferencesTest, "CenizaYLuz.Logic.Catalog.BrokenReferencesAreRefused")
{
	ExpectRefused(*this, TEXT("Shop item"), [](FGameCatalog& C) { C.Shop[0].Item = TEXT("Nope"); });
	ExpectRefused(*this, TEXT("Chest item"), [](FGameCatalog& C) { C.Chests[0].Item = TEXT("Nope"); });
	ExpectRefused(*this, TEXT("Chest zone"), [](FGameCatalog& C) { C.Chests[0].Zone = TEXT("Nope"); });
	ExpectRefused(*this, TEXT("Beacon entry"), [](FGameCatalog& C) { C.Beacons[0].Entry = TEXT("Nope"); });
	ExpectRefused(*this, TEXT("Gate key"), [](FGameCatalog& C) { C.Gates[3].Target = TEXT("Potion"); });
	ExpectRefused(*this, TEXT("Gate flag"), [](FGameCatalog& C) { C.Gates[0].Target = TEXT("Nope"); });
	ExpectRefused(*this, TEXT("Start place"), [](FGameCatalog& C) { C.StartEntry = TEXT("Nope"); });
	ExpectRefused(*this, TEXT("Repeated id"), [](FGameCatalog& C) { C.Chests[1].Id = C.Chests[0].Id; });
	return true;
}

CENIZA_WORLD_TEST(FCatalogPuzzleTest, "CenizaYLuz.Logic.Catalog.PuzzlesNeedAHintAndASoundBoard")
{
	ExpectRefused(*this, TEXT("No hint"), [](FGameCatalog& C) { C.Puzzles[0].HintSign = FName(); });
	ExpectRefused(*this, TEXT("Block outside"), [](FGameCatalog& C) { C.Puzzles[0].Blocks[0] = FIntPoint(9, 0); });
	ExpectRefused(*this, TEXT("Rock on the plate"), [](FGameCatalog& C) { C.Puzzles[0].Solids.Add(C.Puzzles[0].Plates[0]); });
	ExpectRefused(*this, TEXT("No plates"), [](FGameCatalog& C) { C.Puzzles[0].Plates.Empty(); });
	ExpectRefused(*this, TEXT("Order with a stranger"), [](FGameCatalog& C) { C.Puzzles[1].Order.Add(TEXT("Comet")); });
	return true;
}

CENIZA_WORLD_TEST(FCatalogContentTest, "CenizaYLuz.Logic.Catalog.DialoguesAndRulesAreChecked")
{
	ExpectRefused(*this, TEXT("Missing state"), [](FGameCatalog& C) { C.Dialogues.RemoveAt(3); });
	ExpectRefused(*this, TEXT("Stranger speaking"), [](FGameCatalog& C) { C.Dialogues[0].Speaker = TEXT("Nope"); });
	ExpectRefused(*this, TEXT("Repeated line"), [](FGameCatalog& C) { C.Dialogues[0].Line = 1; });
	ExpectRefused(*this, TEXT("Damage factors"), [](FGameCatalog& C) { C.Economy.TempleDamageFactors.Pop(); });
	ExpectRefused(*this, TEXT("Sell factor"), [](FGameCatalog& C) { C.Economy.ShopSellFactor = 2.0; });
	ExpectRefused(*this, TEXT("Temple level"), [](FGameCatalog& C) { C.Shop[1].TempleLevel = 0; });
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
