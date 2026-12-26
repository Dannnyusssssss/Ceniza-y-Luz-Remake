#include "CenizaAbilityTestWorld.h"
#include "CenizaReach.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

namespace
{
	FReach ReachOf(const FGameCatalog& Catalog, const FProgress& Progress)
	{
		FReach Reach;
		FindReach(Catalog, Progress, Reach);
		return Reach;
	}

	const FPlace CaveDoor{TEXT("Cave"), TEXT("FromMarsh")};
	const FPlace CaveFar{TEXT("Cave"), TEXT("Far")};
} // namespace

CENIZA_WORLD_TEST(FReachCatalogTest, "CenizaYLuz.Logic.Reach.TheTestWorldIsValid")
{
	TArray<FString> Errors;
	const bool bOk = ValidateCatalog(MakeAbilityCatalog(), Errors);
	TestEqual(TEXT("No errors"), FString::Join(Errors, TEXT("\n")), FString());
	return TestTrue(TEXT("Valid"), bOk);
}

CENIZA_WORLD_TEST(FReachStartTest, "CenizaYLuz.Logic.Reach.AtFirstOnlyTheNearSide")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	const FReach Reach = ReachOf(Catalog, Fresh(Catalog));
	TestTrue(TEXT("The start"), Reach.CanReach({TEXT("Marsh"), TEXT("Start")}));
	TestFalse(TEXT("Not behind the door of the torches"), Reach.CanReach(CaveDoor));
	TestTrue(TEXT("Its chest"), Reach.Chests.Contains(FName(TEXT("C.Marsh"))));
	TestTrue(TEXT("The blocks"), Reach.Puzzles.Contains(FName(TEXT("P.Blocks"))));
	TestFalse(TEXT("No torches without the Pulse"), Reach.Puzzles.Contains(FName(TEXT("P.Torch"))));
	TestTrue(TEXT("No altar behind its door"), Reach.Shrines.IsEmpty());
	return true;
}

CENIZA_WORLD_TEST(FReachNoDashTest, "CenizaYLuz.Logic.Reach.TheCrackAndTheCrystalAskForTheDash")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	FProgress Progress = Fresh(Catalog);
	Progress.Abilities = {AbilityIds::Pulse};
	Progress.Puzzles = {TEXT("P.Blocks"), TEXT("P.Torch"), TEXT("P.Prism")};
	TArray<FName> Opened;
	RefreshGates(Progress, Catalog, Opened);
	const FReach Reach = ReachOf(Catalog, Progress);
	TestTrue(TEXT("Into the cave"), Reach.CanReach(CaveDoor));
	TestFalse(TEXT("Not over the crack"), Reach.CanReach(CaveFar));
	TestTrue(TEXT("The altar on this side"), Reach.Shrines.Contains(FName(TEXT("S.Dash"))));
	TestFalse(TEXT("Not through the crystal"), Reach.Chests.Contains(FName(TEXT("C.Gem"))));
	TestTrue(TEXT("Nothing to break it with"), Reach.Crystals.IsEmpty() && Reach.BossRooms.IsEmpty());
	Progress.Abilities.Add(AbilityIds::Dash);
	const FReach Dashing = ReachOf(Catalog, Progress);
	TestTrue(TEXT("Over the crack"), Dashing.CanReach(CaveFar));
	TestTrue(TEXT("Through the crystal"), Dashing.Crystals.Contains(FName(TEXT("G.Crystal"))));
	TestTrue(TEXT("The room of the boss"), Dashing.BossRooms.Contains(BossIds::Guardian));
	TestFalse(TEXT("Not past its door"), Dashing.Chests.Contains(FName(TEXT("C.Prize"))));
	return true;
}

CENIZA_WORLD_TEST(FReachInOrderTest, "CenizaYLuz.Logic.Reach.TheWholeChainInOrder")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TArray<FString> Order;
	for (int32 Round = 0; Round < 32 && AdvancePlaythrough(Progress, Catalog); ++Round)
	{
		const auto Note = [&Order](bool bHas, const TCHAR* Name)
		{
			if (bHas && !Order.Contains(Name))
			{
				Order.Add(Name);
			}
		};
		Note(Progress.IsPuzzleSolved(TEXT("P.Blocks")), TEXT("blocks"));
		Note(Progress.HasAbility(AbilityIds::Pulse), TEXT("pulse"));
		Note(Progress.IsPuzzleSolved(TEXT("P.Torch")), TEXT("torches"));
		Note(Progress.IsPuzzleSolved(TEXT("P.Prism")), TEXT("prisms"));
		Note(Progress.HasAbility(AbilityIds::Dash), TEXT("dash"));
		Note(Progress.IsBossDefeated(BossIds::Guardian), TEXT("guardian"));
	}
	TestEqual(
		TEXT("Each thing opens the next"), FString::Join(Order, TEXT(" ")), FString(TEXT("blocks pulse torches prisms dash guardian")));
	TestTrue(TEXT("Behind the boss"), Progress.IsChestOpen(TEXT("C.Prize")) && Progress.IsChestOpen(TEXT("C.Gem")));
	TestFalse(TEXT("The sealed corner never"), Progress.IsChestOpen(TEXT("C.Never")));
	TestFalse(TEXT("The sealed door never"), Progress.IsGateOpen(TEXT("G.Sealed")));
	return true;
}

CENIZA_WORLD_TEST(FReachWideCrackTest, "CenizaYLuz.Logic.Reach.ACrackWiderThanTheDashStaysShut")
{
	FGameCatalog Catalog = MakeAbilityCatalog();
	// 720 cm: more than the Dash covers.
	Catalog.Zones[1].Cracks = {Box(0.0, 0.0, 360.0, 1000.0)};
	FProgress Progress = Fresh(Catalog);
	Progress.Abilities = {AbilityIds::Pulse, AbilityIds::Dash};
	Progress.Puzzles = {TEXT("P.Blocks"), TEXT("P.Torch"), TEXT("P.Prism")};
	TArray<FName> Opened;
	RefreshGates(Progress, Catalog, Opened);
	TestFalse(TEXT("Not over it"), ReachOf(Catalog, Progress).CanReach(CaveFar));
	return true;
}

CENIZA_WORLD_TEST(FReachNoShapeTest, "CenizaYLuz.Logic.Reach.AZoneWithoutShapeIsOpen")
{
	const FGameCatalog Catalog = CenizaWorldTest::MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	const FReach Reach = ReachOf(Catalog, Progress);
	for (const FZoneDef& Zone : Catalog.Zones)
	{
		for (const FName Entry : Zone.Entries)
		{
			// Without exits in the data only the start zone is come into.
			TestEqual(Entry.ToString(), Reach.CanReach({Zone.Id, Entry}), Zone.Id == Catalog.StartZone);
		}
	}
	TestTrue(TEXT("Its chest"), Reach.Chests.Contains(FName(TEXT("C.Sparks"))));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
