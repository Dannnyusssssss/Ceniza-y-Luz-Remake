#pragma once

#include "Dom/JsonObject.h"
#include "Engine/DataTable.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS

/** Tables made in memory from the text files of Data/, for the tests that check them before (or without) an import. */
namespace CenizaTestData
{
	/** A table made in memory from CSV text, as the importer would fill it. */
	inline UDataTable* MakeTable(FAutomationTestBase& Test, UScriptStruct* Struct, const FString& Csv)
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = Struct;
		for (const FString& Problem : Table->CreateTableFromCSVString(Csv))
		{
			Test.AddError(Problem);
		}
		return Table;
	}

	inline FString Capitalized(FString Text)
	{
		if (!Text.IsEmpty())
		{
			Text[0] = FChar::ToUpper(Text[0]);
		}
		return Text;
	}

	/** Data/Guardian.json as the one row of its table: "attacks.sweep.windup" goes to the column SweepWindup. */
	inline bool GuardianCsv(FString& Out)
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
} // namespace CenizaTestData

#endif // WITH_DEV_AUTOMATION_TESTS
