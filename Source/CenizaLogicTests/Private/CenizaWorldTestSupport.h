#pragma once

#include "CoreMinimal.h"

#include "CenizaEconomy.h"
#include "CenizaProgress.h"
#include "CenizaTestFlags.h"
#include "CenizaWorld.h"

/** A small made-up world for the tests of economy, puzzles, dialogues, progress and saves. */
namespace CenizaWorldTest
{
	using namespace Ceniza;

	inline FItemDef Item(const TCHAR* Id, EItemType Type, int32 MaxCount, bool bSellable = false)
	{
		return {FName(Id), Type, MaxCount, bSellable, FName(), FName()};
	}

	inline FDialogueLine Line(
		const TCHAR* Npc, EDialogueState State, int32 Number, const TCHAR* Speaker, const TCHAR* Alba, const TCHAR* Ciro)
	{
		return {FName(Npc), State, Number, FName(Speaker), FName(Alba), FName(Ciro)};
	}

	inline FPuzzleDef BlockPuzzle()
	{
		FPuzzleDef Puzzle;
		Puzzle.Id = TEXT("P.Blocks");
		Puzzle.Zone = TEXT("Woods");
		Puzzle.HintSign = TEXT("S.Blocks");
		Puzzle.Kind = EPuzzleKind::Blocks;
		Puzzle.Origin = FVector2D(-600.0, 700.0);
		Puzzle.CellSize = 200.0;
		Puzzle.Cols = 6;
		Puzzle.Rows = 6;
		Puzzle.Solids = {FIntPoint(3, 2), FIntPoint(1, 4)};
		Puzzle.Blocks = {FIntPoint(2, 1)};
		Puzzle.Plates = {FIntPoint(4, 4)};
		return Puzzle;
	}

	inline FPuzzleDef SequencePuzzle()
	{
		FPuzzleDef Puzzle;
		Puzzle.Id = TEXT("P.Seq");
		Puzzle.Zone = TEXT("Woods");
		Puzzle.HintSign = TEXT("S.Mural");
		Puzzle.Kind = EPuzzleKind::Sequence;
		Puzzle.Switches = {TEXT("Moon"), TEXT("Sun"), TEXT("Star")};
		Puzzle.Order = {TEXT("Sun"), TEXT("Star"), TEXT("Moon")};
		return Puzzle;
	}

	inline FGameCatalog MakeCatalog()
	{
		FGameCatalog C;
		C.Characters = {TEXT("Alba"), TEXT("Ciro")};
		C.Items = {Item(TEXT("Sparks"), EItemType::Currency, 1000), Item(TEXT("Potion"), EItemType::Potion, 5, true),
			Item(TEXT("Temple"), EItemType::Temple, 5), Item(TEXT("HeartFragment"), EItemType::HeartFragment, 99),
			Item(TEXT("KeyClaro"), EItemType::Key, 1), Item(TEXT("Talisman"), EItemType::Special, 1),
			Item(TEXT("SparkAmulet"), EItemType::Special, 1), Item(TEXT("FirmStone"), EItemType::Special, 1),
			Item(TEXT("SeekerPendant"), EItemType::Special, 1), Item(TEXT("EchoSeal"), EItemType::Special, 1),
			Item(TEXT("BreakShard"), EItemType::Special, 1)};
		C.Shop = {{TEXT("Oren.Potion"), TEXT("Oren"), TEXT("Potion"), 30, 0, -1, 1},
			{TEXT("Oren.Temple2"), TEXT("Oren"), TEXT("Temple"), 60, 2, 1, 2},
			{TEXT("Oren.Temple3"), TEXT("Oren"), TEXT("Temple"), 120, 3, 1, 3},
			{TEXT("Oren.Temple4"), TEXT("Oren"), TEXT("Temple"), 200, 4, 1, 4},
			{TEXT("Oren.Temple5"), TEXT("Oren"), TEXT("Temple"), 320, 5, 1, 5},
			{TEXT("Oren.Talisman"), TEXT("Oren"), TEXT("Talisman"), 150, 0, 1, 6},
			{TEXT("Peddler.Potion"), TEXT("Peddler"), TEXT("Potion"), 40, 0, 2, 1}};
		C.Chests = {{TEXT("C.Sparks"), TEXT("Village"), TEXT("Sparks"), 25}, {TEXT("C.Temple"), TEXT("Woods"), TEXT("Temple"), 1},
			{TEXT("C.Potion"), TEXT("Woods"), TEXT("Potion"), 2}, {TEXT("C.Fragment"), TEXT("Woods"), TEXT("HeartFragment"), 1},
			{TEXT("C.Key"), TEXT("Woods"), TEXT("KeyClaro"), 1}};
		C.Npcs = {TEXT("Elder")};
		C.Dialogues = {Line(TEXT("Elder"), EDialogueState::Before, 2, TEXT("Player"), TEXT("Before2.Alba"), TEXT("Before2.Ciro")),
			Line(TEXT("Elder"), EDialogueState::Before, 1, TEXT("Elder"), TEXT("Before1"), TEXT("Before1")),
			Line(TEXT("Elder"), EDialogueState::After, 1, TEXT("Elder"), TEXT("After1"), TEXT("After1")),
			Line(TEXT("Elder"), EDialogueState::Finished, 1, TEXT("Elder"), TEXT("Done.Alba"), TEXT("Done.Ciro"))};
		C.Zones = {{TEXT("Village"), TEXT("Zone.Village"), {TEXT("Start"), TEXT("FromWoods"), TEXT("Plaza")}},
			{TEXT("Woods"), TEXT("Zone.Woods"), {TEXT("FromVillage"), TEXT("Clearing")}}};
		C.Beacons = {{TEXT("B.Plaza"), TEXT("Village"), TEXT("Plaza")}, {TEXT("B.Clearing"), TEXT("Woods"), TEXT("Clearing")}};
		C.Gates = {{TEXT("G.Blade"), TEXT("Village"), EGateKind::Flag, TEXT("BladeTaken")},
			{TEXT("G.Blocks"), TEXT("Woods"), EGateKind::Puzzle, TEXT("P.Blocks")},
			{TEXT("G.Seq"), TEXT("Woods"), EGateKind::Puzzle, TEXT("P.Seq")},
			{TEXT("G.Key"), TEXT("Woods"), EGateKind::Key, TEXT("KeyClaro")}};
		C.Puzzles = {BlockPuzzle(), SequencePuzzle()};
		C.StartZone = TEXT("Village");
		C.StartEntry = TEXT("Start");

		C.Economy.BeaconHealFraction = 1.0;
		C.Economy.PotionHealQuarters = 8;
		C.Economy.ShopSellFactor = 0.5;
		C.Economy.TempleDamageFactors = {1.0, 1.25, 1.5, 1.75, 2.0};
		C.Economy.TempleOverflowSparks = 50;
		C.Economy.FragmentsPerHeart = 4;
		C.Interact = {150.0, 50.0, 0.8, 0.6, 100.0};
		C.Health.StartHearts = 4;
		C.Health.QuartersPerHeart = 4;
		C.Health.MaxHearts = 6;
		C.Kit = {{3, 3, 1, 3.0}, {0.2, 0.06}, {2.5, 1.75}};
		C.Talismans = {2, 0.75, 1, 2, 1.5, 1.35, 2.25, 3.0, 1.0};
		return C;
	}

	inline FProgress Rich(const FGameCatalog& Catalog, int32 Sparks = 1000)
	{
		FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
		AddSparks(Progress, Catalog, Sparks);
		return Progress;
	}

	inline int32 CountOf(const FProgress& Progress, const TCHAR* Item)
	{
		return Progress.Inventory.Count(FName(Item));
	}
} // namespace CenizaWorldTest

#define CENIZA_WORLD_TEST(ClassName, PrettyName)                                                                                           \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(ClassName, PrettyName, CENIZA_LOGIC_TEST_FLAGS)                                                       \
	bool ClassName::RunTest(const FString& Parameters)
