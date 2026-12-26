#include "CenizaWorldData.h"
#include "CenizaZoneRows.h"
#include "Dom/JsonObject.h"
#include "Engine/DataTable.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags LoaderFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** A table made in memory from CSV text, as the importer would fill it. */
	UDataTable* MakeTable(FAutomationTestBase& Test, UScriptStruct* Struct, const FString& Csv)
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = Struct;
		for (const FString& Problem : Table->CreateTableFromCSVString(Csv))
		{
			Test.AddError(Problem);
		}
		return Table;
	}

	FString Capitalized(FString Text)
	{
		if (!Text.IsEmpty())
		{
			Text[0] = FChar::ToUpper(Text[0]);
		}
		return Text;
	}

	/** Data/Guardian.json as the one row of its table: "attacks.sweep.windup" goes to the column SweepWindup. */
	bool GuardianCsv(FString& Out)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), TEXT("Guardian.json"))))
		{
			return false;
		}
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			return false;
		}
		FString Header = TEXT("Name");
		FString Row = Root->GetStringField(TEXT("id"));
		const auto Add = [&Header, &Row](const FString& Column, const FString& Value)
		{
			Header += TEXT(",") + Column;
			Row += TEXT(",") + Value;
		};
		for (const auto& Field : Root->Values)
		{
			double Number = 0.0;
			if (Field.Value->Type == EJson::Number && Field.Value->TryGetNumber(Number))
			{
				Add(Capitalized(FString(Field.Key)), FString::SanitizeFloat(Number, 0));
			}
		}
		for (const auto& Stage : Root->GetObjectField(TEXT("patterns"))->Values)
		{
			TArray<FString> Names;
			for (const TSharedPtr<FJsonValue>& Name : Stage.Value->AsArray())
			{
				Names.Add(Name->AsString());
			}
			Add(Capitalized(FString(Stage.Key)), FString::Join(Names, TEXT(";")));
		}
		for (const auto& Attack : Root->GetObjectField(TEXT("attacks"))->Values)
		{
			for (const auto& Field : Attack.Value->AsObject()->Values)
			{
				Add(Capitalized(FString(Attack.Key)) + Capitalized(FString(Field.Key)), FString::SanitizeFloat(Field.Value->AsNumber(), 0));
			}
		}
		Out = Header + TEXT("\n") + Row + TEXT("\n");
		return true;
	}

	bool HasErrorWith(const TArray<FString>& Errors, const TCHAR* Part)
	{
		return Errors.ContainsByPredicate([Part](const FString& Error) { return Error.Contains(Part); });
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardianDataTest, "CenizaYLuz.Data.World.GuardianDataIsInRange", LoaderFlags)
bool FGuardianDataTest::RunTest(const FString& Parameters)
{
	FString Csv;
	FCenizaWorldTables Tables;
	if (!TestTrue(TEXT("Guardian.json can be read"), GuardianCsv(Csv)) || !TestTrue(TEXT("Tables"), CenizaWorldData::LoadTables(Tables)))
	{
		return false;
	}
	Tables.Guardian = MakeTable(*this, FCenizaGuardianRow::StaticStruct(), Csv);
	Ceniza::FGameCatalog Catalog;
	TArray<FString> Errors;
	CenizaWorldData::BuildCatalog(Tables, Catalog, &Errors);
	TestEqual(TEXT("No errors"), FString::Join(Errors, TEXT("\n")), FString());
	TestTrue(TEXT("The Guardian is in"), Catalog.bHasGuardian);
	TArray<FString> Ranges;
	TestTrue(TEXT("Every number in its range"), Ceniza::ValidateGuardian(Catalog.Guardian, Ranges));
	TestTrue(TEXT("Two patterns"), !Catalog.Guardian.Stage1.IsEmpty() && !Catalog.Guardian.Stage2.IsEmpty());
	TestTrue(TEXT("Three attacks with harm"),
		Catalog.Guardian.Sweep.Damage > 0.0 && Catalog.Guardian.Spikes.Damage > 0.0 && Catalog.Guardian.Shards.Damage > 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FZoneShapeErrorsTest, "CenizaYLuz.Data.World.BadShapeRowsAreReported", LoaderFlags)
bool FZoneShapeErrorsTest::RunTest(const FString& Parameters)
{
	FCenizaWorldTables Tables;
	if (!TestTrue(TEXT("Tables"), CenizaWorldData::LoadTables(Tables)))
	{
		return false;
	}
	// Each of these is wrong in its own way; none may stop the load by crashing.
	Tables.ZoneShapes = MakeTable(*this, FCenizaZoneShapeRow::StaticStruct(),
		TEXT("Name,Zone,Kind,Ref,X,Y,HalfX,HalfY,Height\n") //
		TEXT("a,Lumbre,bounds,,0,0,3000,3000,0\n")			//
		TEXT("nowhere,Nowhere,wall,,0,0,10,10,0\n")			//
		TEXT("kind,Lumbre,moat,,0,0,10,10,0\n")				//
		TEXT("flat,Lumbre,wall,,0,0,0,10,0\n")				//
		TEXT("gate,Lumbre,gate,NoGate,0,0,10,10,0\n")		//
		TEXT("exit,Lumbre,exit,NoExit,0,0,10,10,0\n")		//
		TEXT("chest,Lumbre,chest,NoChest,0,0,0,0,0\n")		//
		TEXT("entry,Lumbre,entry,NoEntry,0,0,0,0,0\n")		//
		TEXT("stone,Lumbre,stone,NoSwitch,0,0,0,0,0\n"));
	AddExpectedError(TEXT("."), EAutomationExpectedErrorFlags::Contains, 0);
	Ceniza::FGameCatalog Catalog;
	TArray<FString> Errors;
	TestFalse(TEXT("Not accepted"), CenizaWorldData::BuildCatalog(Tables, Catalog, &Errors));
	for (const TCHAR* Row : {TEXT("row nowhere"), TEXT("row kind"), TEXT("row flat"), TEXT("row gate"), TEXT("row exit"), TEXT("row chest"),
			 TEXT("row entry"), TEXT("row stone")})
	{
		TestTrue(FString::Printf(TEXT("Reports %s"), Row), HasErrorWith(Errors, Row));
	}
	TestTrue(TEXT("And the arrival points left without a place"), HasErrorWith(Errors, TEXT("has no place")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
