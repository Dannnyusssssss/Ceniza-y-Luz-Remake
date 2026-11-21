#include "CenizaDataRows.h"
#include "Engine/DataTable.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableCore.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags ContentTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const TCHAR* const BalancePath = TEXT("/Game/Data/DT_Balance.DT_Balance");
	const TCHAR* const CharactersPath = TEXT("/Game/Data/DT_Characters.DT_Characters");
	const TCHAR* const QualityPath = TEXT("/Game/Data/DT_Quality.DT_Quality");
	const TCHAR* const ContentTestTextsPath = TEXT("/Game/Data/ST_Texts.ST_Texts");

	constexpr int32 QualityLevelCount = 4;
	constexpr float MaxFlashesPerSecond = 3.0f;

	bool HasText(const UStringTable* Table, const FName Key)
	{
		FString Source;
		return Table && Table->GetStringTable()->GetSourceString(FTextKey(Key.ToString()), Source) && !Source.IsEmpty();
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaDataBalanceContentTest, "CenizaYLuz.Data.Content.Balance", ContentTestFlags)

bool FCenizaDataBalanceContentTest::RunTest(const FString& Parameters)
{
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, BalancePath);
	if (!TestNotNull(TEXT("DT_Balance loads"), Table))
	{
		return false;
	}
	TestTrue(TEXT("DT_Balance uses FCenizaBalanceRow"), Table->GetRowStruct() == FCenizaBalanceRow::StaticStruct());
	TestTrue(TEXT("DT_Balance has rows"), Table->GetRowMap().Num() > 0);

	Table->ForeachRow<FCenizaBalanceRow>(TEXT("BalanceContent"),
		[this](const FName& Name, const FCenizaBalanceRow& Row)
		{
			TestTrue(FString::Printf(TEXT("%s: Min <= Value <= Max"), *Name.ToString()), Row.Min <= Row.Value && Row.Value <= Row.Max);
			TestTrue(FString::Printf(TEXT("%s: name starts with its group"), *Name.ToString()),
				Name.ToString().StartsWith(Row.Group.ToString() + TEXT(".")));
		});

	const FCenizaBalanceRow* Flashes = Table->FindRow<FCenizaBalanceRow>(TEXT("Feedback.MaxFlashesPerSecond"), TEXT("BalanceContent"));
	if (TestNotNull(TEXT("Feedback.MaxFlashesPerSecond exists"), Flashes))
	{
		TestTrue(TEXT("Flashes never exceed 3 per second"), Flashes->Value <= MaxFlashesPerSecond && Flashes->Max <= MaxFlashesPerSecond);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaDataCharactersContentTest, "CenizaYLuz.Data.Content.Characters", ContentTestFlags)

bool FCenizaDataCharactersContentTest::RunTest(const FString& Parameters)
{
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, CharactersPath);
	const UStringTable* Texts = LoadObject<UStringTable>(nullptr, ContentTestTextsPath);
	if (!TestNotNull(TEXT("DT_Characters loads"), Table) || !TestNotNull(TEXT("ST_Texts loads"), Texts))
	{
		return false;
	}
	TestTrue(TEXT("DT_Characters uses FCenizaCharacterRow"), Table->GetRowStruct() == FCenizaCharacterRow::StaticStruct());

	for (const TCHAR* Id : {TEXT("Alba"), TEXT("Ciro")})
	{
		const FCenizaCharacterRow* Row = Table->FindRow<FCenizaCharacterRow>(Id, TEXT("CharactersContent"));
		if (!TestNotNull(FString::Printf(TEXT("%s exists"), Id), Row))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s: name text exists"), Id), HasText(Texts, Row->NameKey));
		TestTrue(FString::Printf(TEXT("%s: tagline text exists"), Id), HasText(Texts, Row->TaglineKey));
		TestNotNull(FString::Printf(TEXT("%s: sibling exists"), Id),
			Table->FindRow<FCenizaCharacterRow>(Row->SiblingId, TEXT("CharactersContent")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaDataQualityContentTest, "CenizaYLuz.Data.Content.Quality", ContentTestFlags)

bool FCenizaDataQualityContentTest::RunTest(const FString& Parameters)
{
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, QualityPath);
	if (!TestNotNull(TEXT("DT_Quality loads"), Table))
	{
		return false;
	}
	TestEqual(TEXT("DT_Quality has one row per quality level"), Table->GetRowMap().Num(), QualityLevelCount);

	const TCHAR* const Names[QualityLevelCount] = {TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic")};
	for (int32 Level = 0; Level < QualityLevelCount; ++Level)
	{
		const FCenizaQualityRow* Row = Table->FindRow<FCenizaQualityRow>(Names[Level], TEXT("QualityContent"));
		if (TestNotNull(FString::Printf(TEXT("%s exists"), Names[Level]), Row))
		{
			TestEqual(FString::Printf(TEXT("%s level"), Names[Level]), Row->Level, Level);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaDataTextsContentTest, "CenizaYLuz.Data.Content.Texts", ContentTestFlags)

bool FCenizaDataTextsContentTest::RunTest(const FString& Parameters)
{
	const UStringTable* Texts = LoadObject<UStringTable>(nullptr, ContentTestTextsPath);
	if (!TestNotNull(TEXT("ST_Texts loads"), Texts))
	{
		return false;
	}
	FString Title;
	TestTrue(TEXT("Game.Title exists"), Texts->GetStringTable()->GetSourceString(FTextKey(TEXT("Game.Title")), Title));
	TestEqual(TEXT("Game.Title value"), Title, FString(TEXT("Ceniza y Luz")));
	TestTrue(TEXT("Engine credits exist"), HasText(Texts, TEXT("Credits.Engine")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
