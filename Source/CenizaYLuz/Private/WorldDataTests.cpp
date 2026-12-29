#include "CenizaEconomy.h"
#include "CenizaPlaythroughTestSupport.h"
#include "CenizaWorld.h"
#include "CenizaWorldData.h"
#include "CenizaWorldRows.h"
#include "CenizaZone.h"
#include "CenizaZoneRows.h"
#include "Engine/DataTable.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableCore.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags WorldDataFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	bool WorldHasText(const UStringTable* Table, const FName Key)
	{
		FString Source;
		return Table && Table->GetStringTable()->GetSourceString(FTextKey(Key.ToString()), Source) && !Source.IsEmpty();
	}

	/** The catalog of the imported data; reports why if it cannot be built. */
	bool LoadWorld(FAutomationTestBase& Test, Ceniza::FGameCatalog& Out)
	{
		TArray<FString> Errors;
		const bool bOk = CenizaWorldData::LoadCatalog(Out, &Errors);
		for (const FString& Error : Errors)
		{
			Test.AddError(Error);
		}
		return Test.TestTrue(TEXT("The catalog builds from the imported data"), bOk);
	}

	struct FWorldColumn
	{
		const TCHAR* Name;
		FFieldClass* Type;
	};

	void CheckWorldColumns(FAutomationTestBase& Test, const UScriptStruct* Struct, const TArray<FWorldColumn>& Columns)
	{
		int32 PropertyCount = 0;
		for (TFieldIterator<FProperty> It(Struct, EFieldIteratorFlags::ExcludeSuper); It; ++It)
		{
			++PropertyCount;
		}
		Test.TestEqual(*FString::Printf(TEXT("%s: number of columns"), *Struct->GetName()), PropertyCount, Columns.Num());
		for (const FWorldColumn& Column : Columns)
		{
			const FProperty* Property = Struct->FindPropertyByName(Column.Name);
			if (Test.TestNotNull(*FString::Printf(TEXT("%s: column %s exists"), *Struct->GetName(), Column.Name), Property))
			{
				Test.TestTrue(*FString::Printf(TEXT("%s: column %s has the expected type"), *Struct->GetName(), Column.Name),
					Property->GetClass() == Column.Type);
			}
		}
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldRowColumnsTest, "CenizaYLuz.Data.World.Columns", WorldDataFlags)
bool FWorldRowColumnsTest::RunTest(const FString& Parameters)
{
	FFieldClass* const Name = FNameProperty::StaticClass();
	FFieldClass* const Int = FIntProperty::StaticClass();
	FFieldClass* const Float = FFloatProperty::StaticClass();
	FFieldClass* const Str = FStrProperty::StaticClass();
	CheckWorldColumns(*this, FCenizaItemRow::StaticStruct(),
		{{TEXT("Type"), Name}, {TEXT("NameKey"), Name}, {TEXT("DescriptionKey"), Name}, {TEXT("MaxCount"), Int},
			{TEXT("Sellable"), FBoolProperty::StaticClass()}});
	CheckWorldColumns(*this, FCenizaShopRow::StaticStruct(),
		{{TEXT("Vendor"), Name}, {TEXT("Item"), Name}, {TEXT("Price"), Int}, {TEXT("TempleLevel"), Int}, {TEXT("Stock"), Int},
			{TEXT("Order"), Int}});
	CheckWorldColumns(*this, FCenizaChestRow::StaticStruct(), {{TEXT("Zone"), Name}, {TEXT("Item"), Name}, {TEXT("Amount"), Int}});
	CheckWorldColumns(*this, FCenizaNpcRow::StaticStruct(),
		{{TEXT("NameKey"), Name}, {TEXT("RoleKey"), Name}, {TEXT("Model"), Name}, {TEXT("HeightScale"), Float}, {TEXT("SkinColor"), Str},
			{TEXT("HairColor"), Str}, {TEXT("EyesColor"), Str}, {TEXT("IrisColor"), Str}, {TEXT("OutfitColor"), Str},
			{TEXT("OutfitDarkColor"), Str}, {TEXT("AccentColor"), Str}, {TEXT("PantsColor"), Str}, {TEXT("BootsColor"), Str}});
	CheckWorldColumns(*this, FCenizaDialogueRow::StaticStruct(),
		{{TEXT("Npc"), Name}, {TEXT("State"), Name}, {TEXT("Line"), Int}, {TEXT("Speaker"), Name}, {TEXT("TextKeyAlba"), Name},
			{TEXT("TextKeyCiro"), Name}});
	CheckWorldColumns(*this, FCenizaExitRow::StaticStruct(), {{TEXT("Zone"), Name}, {TEXT("ToZone"), Name}, {TEXT("ToEntry"), Name}});
	CheckWorldColumns(*this, FCenizaSignRow::StaticStruct(), {{TEXT("Zone"), Name}, {TEXT("TextKey"), Name}});
	CheckWorldColumns(*this, FCenizaEnemyGroupRow::StaticStruct(), {{TEXT("Zone"), Name}, {TEXT("Spread"), Float}, {TEXT("Kinds"), Str}});
	CheckWorldColumns(*this, FCenizaZoneShapeRow::StaticStruct(),
		{{TEXT("Zone"), Name}, {TEXT("Kind"), Name}, {TEXT("Ref"), Name}, {TEXT("X"), Float}, {TEXT("Y"), Float}, {TEXT("HalfX"), Float},
			{TEXT("HalfY"), Float}, {TEXT("Height"), Float}});
	CheckWorldColumns(
		*this, FCenizaShrineRow::StaticStruct(), {{TEXT("Zone"), Name}, {TEXT("Ability"), Name}, {TEXT("X"), Float}, {TEXT("Y"), Float}});
	CheckWorldColumns(*this, FCenizaBossRoomRow::StaticStruct(),
		{{TEXT("Zone"), Name}, {TEXT("X"), Float}, {TEXT("Y"), Float}, {TEXT("YawDegrees"), Float}, {TEXT("MinX"), Float},
			{TEXT("MaxX"), Float}, {TEXT("MinY"), Float}, {TEXT("MaxY"), Float}});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldCatalogContentTest, "CenizaYLuz.Data.World.Catalog", WorldDataFlags)
bool FWorldCatalogContentTest::RunTest(const FString& Parameters)
{
	Ceniza::FGameCatalog Catalog;
	if (!LoadWorld(*this, Catalog))
	{
		return false;
	}
	TestEqual(TEXT("Two twins"), Catalog.Characters.Num(), 2);
	TestEqual(TEXT("Twelve items"), Catalog.Items.Num(), 12);
	TestEqual(TEXT("Eight shop rows"), Catalog.Shop.Num(), 8);
	TestEqual(TEXT("Four villagers"), Catalog.Npcs.Num(), 4);
	TestEqual(TEXT("Chests"), Catalog.Chests.Num(), 18);
	TestEqual(TEXT("Zones"), Catalog.Zones.Num(), 4);
	TestEqual(TEXT("Beacons"), Catalog.Beacons.Num(), 7);
	TestEqual(TEXT("Gates"), Catalog.Gates.Num(), 12);
	TestEqual(TEXT("Puzzles"), Catalog.Puzzles.Num(), 5);
	TestEqual(TEXT("Exits"), Catalog.Exits.Num(), 6);
	TestEqual(TEXT("Signs"), Catalog.Signs.Num(), 16);
	TestEqual(TEXT("Groups of enemies"), Catalog.EnemyGroups.Num(), 15);
	TestEqual(TEXT("Altars"), Catalog.Shrines.Num(), 2);
	TestEqual(TEXT("Boss rooms"), Catalog.BossRooms.Num(), 1);
	TestNotNull(TEXT("The talisman is where the rules look for it"), Catalog.FindItem(Ceniza::ItemIds::Talisman));
	TestTrue(TEXT("The game starts in the village"), Catalog.StartZone == FName(TEXT("Lumbre")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldTextsContentTest, "CenizaYLuz.Data.World.TextKeys", WorldDataFlags)
bool FWorldTextsContentTest::RunTest(const FString& Parameters)
{
	Ceniza::FGameCatalog Catalog;
	FCenizaWorldTables Tables;
	const UStringTable* Texts = LoadObject<UStringTable>(nullptr, TEXT("/Game/Data/ST_Texts.ST_Texts"));
	if (!LoadWorld(*this, Catalog) || !CenizaWorldData::LoadTables(Tables) || !TestNotNull(TEXT("ST_Texts loads"), Texts))
	{
		return false;
	}
	const auto Expect = [this, Texts](FName Key)
	{ TestTrue(FString::Printf(TEXT("Text %s exists"), *Key.ToString()), WorldHasText(Texts, Key)); };
	for (const Ceniza::FItemDef& Item : Catalog.Items)
	{
		Expect(Item.NameKey);
		Expect(Item.DescriptionKey);
	}
	for (const Ceniza::FZoneDef& Zone : Catalog.Zones)
	{
		Expect(Zone.NameKey);
	}
	for (const Ceniza::FDialogueLine& Line : Catalog.Dialogues)
	{
		Expect(Line.TextKeyAlba);
		Expect(Line.TextKeyCiro);
	}
	Tables.Npcs->ForeachRow<FCenizaNpcRow>(TEXT("WorldTexts"),
		[&Expect](const FName&, const FCenizaNpcRow& Row)
		{
			Expect(Row.NameKey);
			Expect(Row.RoleKey);
		});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldZoneThingsContentTest, "CenizaYLuz.Data.World.ChestsSignsAndGroups", WorldDataFlags)
bool FWorldZoneThingsContentTest::RunTest(const FString& Parameters)
{
	using namespace Ceniza;
	FGameCatalog Catalog;
	const UStringTable* Texts = LoadObject<UStringTable>(nullptr, TEXT("/Game/Data/ST_Texts.ST_Texts"));
	const UDataTable* Enemies = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Enemies.DT_Enemies"));
	if (!LoadWorld(*this, Catalog) || !TestNotNull(TEXT("ST_Texts loads"), Texts) || !TestNotNull(TEXT("DT_Enemies loads"), Enemies))
	{
		return false;
	}
	const auto Expect = [this, Texts](FName Key)
	{ TestTrue(FString::Printf(TEXT("Text %s exists"), *Key.ToString()), WorldHasText(Texts, Key)); };
	// Every chest of the game has something to say.
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	for (const FChestDef& Chest : Catalog.Chests)
	{
		const FGrantResult Grant = OpenChest(Progress, Catalog, Chest.Id);
		Expect(DescribeChest(Grant, Progress, Catalog).Key);
	}
	for (const FSignDef& Sign : Catalog.Signs)
	{
		Expect(Sign.TextKey);
	}
	for (const FEnemyGroupDef& Group : Catalog.EnemyGroups)
	{
		for (const FName Kind : Group.Kinds)
		{
			TestTrue(
				FString::Printf(TEXT("%s: %s is an enemy"), *Group.Id.ToString(), *Kind.ToString()), Enemies->GetRowMap().Contains(Kind));
		}
	}
	for (const FPuzzleDef& Puzzle : Catalog.Puzzles)
	{
		TestEqual(FString::Printf(TEXT("%s: a symbol per switch"), *Puzzle.Id.ToString()), Puzzle.Symbols.Num(), Puzzle.Switches.Num());
		for (const FName Symbol : Puzzle.Symbols)
		{
			Expect(FName(*(TEXT("Symbol.") + Symbol.ToString())));
		}
		TestNotNull(FString::Printf(TEXT("%s: its hint is a sign"), *Puzzle.Id.ToString()), Catalog.FindSign(Puzzle.HintSign));
	}
	// The keys the integration asks for by name.
	for (const TCHAR* Key : {TEXT("Prompt.Press"), TEXT("Save.Corrupt"), TEXT("Save.Repaired"), TEXT("Settings.Cleared"),
			 TEXT("World.RestSaved"), TEXT("World.RestFailed"), TEXT("World.BladeTaken"), TEXT("World.PuzzleSolved")})
	{
		Expect(FName(Key));
	}
	// And the ones of the abilities, the boss and the goals.
	for (const TCHAR* Key : {TEXT("Objective.Blade"), TEXT("Objective.Forest"), TEXT("Objective.Blocks"), TEXT("Objective.Key"),
			 TEXT("Objective.Clearing"), TEXT("Objective.Seal"), TEXT("Objective.Mist"), TEXT("Objective.MarshBlocks"),
			 TEXT("Objective.Pulse"), TEXT("Objective.Torches"), TEXT("Objective.Cave"), TEXT("Objective.Prisms"),
			 TEXT("Objective.Impulse"), TEXT("Objective.Crack"), TEXT("Objective.Guardian"), TEXT("Objective.FortressSealed"),
			 TEXT("Prompt.Shrine.Pulse"), TEXT("Prompt.Shrine.Dash"), TEXT("World.AbilityLearned.Pulse"), TEXT("World.AbilityLearned.Dash"),
			 TEXT("World.GateLocked.Boss"), TEXT("World.GateLocked.Shatter"), TEXT("World.GateLocked.Sealed"), TEXT("World.GateShattered"),
			 TEXT("World.CrackReturn"), TEXT("Hud.BossPhase"), TEXT("Boss.Guardian.Name")})
	{
		Expect(FName(Key));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldPuzzlesContentTest, "CenizaYLuz.Data.World.PuzzlesCanBeSolved", WorldDataFlags)
bool FWorldPuzzlesContentTest::RunTest(const FString& Parameters)
{
	Ceniza::FGameCatalog Catalog;
	if (!LoadWorld(*this, Catalog))
	{
		return false;
	}
	for (const Ceniza::FPuzzleDef& Puzzle : Catalog.Puzzles)
	{
		if (Puzzle.Kind == Ceniza::EPuzzleKind::Blocks)
		{
			TestTrue(FString::Printf(TEXT("%s has a solution"), *Puzzle.Id.ToString()), Ceniza::ShortestSolution(Puzzle) > 0);
			continue;
		}
		Ceniza::FPuzzleState State;
		State.Enter(Puzzle, false);
		for (const FName Switch : Puzzle.Order)
		{
			State.PressSwitch(Puzzle, Switch);
		}
		TestTrue(FString::Printf(TEXT("%s is solved by its order"), *Puzzle.Id.ToString()), State.IsSolved());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldPlaythroughTest, "CenizaYLuz.Data.World.ForestCanBeCrossedAndSaved", WorldDataFlags)
bool FWorldPlaythroughTest::RunTest(const FString& Parameters)
{
	Ceniza::FGameCatalog Catalog;
	if (!LoadWorld(*this, Catalog))
	{
		return false;
	}
	const Ceniza::FProgress Done = CenizaPlaythroughTest::PlayAll(*this, Catalog);
	TestEqual(TEXT("The goal after everything"), Ceniza::CurrentObjective(Done), FName(TEXT("Objective.FortressSealed")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldBalanceContentTest, "CenizaYLuz.Data.World.BalanceRows", WorldDataFlags)
bool FWorldBalanceContentTest::RunTest(const FString& Parameters)
{
	FCenizaWorldTables Tables;
	if (!TestTrue(TEXT("Tables load"), CenizaWorldData::LoadTables(Tables)))
	{
		return false;
	}
	TArray<FName> Rows;
	CenizaWorldData::GetRequiredRows(Rows);
	TestEqual(TEXT("Fifty eight numbers"), Rows.Num(), 58);
	for (const FName Row : Rows)
	{
		TestTrue(FString::Printf(TEXT("%s exists"), *Row.ToString()), Tables.Balance->GetRowMap().Contains(Row));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldCellsTest, "CenizaYLuz.Data.World.CellListsAreChecked", WorldDataFlags)
bool FWorldCellsTest::RunTest(const FString& Parameters)
{
	TArray<FIntPoint> Cells;
	TestTrue(TEXT("Two cells"), CenizaWorldData::ParseCells(TEXT("3:2;1:4"), Cells) && Cells.Num() == 2);
	TestEqual(TEXT("Column and row"), Cells[0], FIntPoint(3, 2));
	TestTrue(TEXT("Empty is none"), CenizaWorldData::ParseCells(FString(), Cells) && Cells.IsEmpty());
	TestFalse(TEXT("No colon"), CenizaWorldData::ParseCells(TEXT("3"), Cells));
	TestFalse(TEXT("Not a number"), CenizaWorldData::ParseCells(TEXT("a:1"), Cells));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
