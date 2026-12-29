#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "Internationalization/Regex.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/Csv/CsvParser.h"

#include "CenizaDialogueText.h"

#include "UI/Kit/CenizaUiArt.h"
#include "UI/Panels/CenizaPanelParts.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags PanelTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	TArray<TArray<FString>> ReadRows(const TCHAR* File)
	{
		TArray<TArray<FString>> Out;
		FString Content;
		if (!FFileHelper::LoadFileToString(Content, *FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), File)))
		{
			return Out;
		}
		const FCsvParser Parser(MoveTemp(Content));
		for (const TArray<const TCHAR*>& Row : Parser.GetRows())
		{
			TArray<FString>& Cells = Out.AddDefaulted_GetRef();
			for (const TCHAR* Cell : Row)
			{
				Cells.Add(Cell);
			}
		}
		return Out;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaDialoguePagesDataTest, "CenizaYLuz.Data.Panels.EveryLineAndSignFitsItsPages", PanelTestFlags)

bool FCenizaDialoguePagesDataTest::RunTest(const FString& Parameters)
{
	TMap<FString, FString> Texts;
	for (const TArray<FString>& Row : ReadRows(TEXT("Texts.csv")))
	{
		if (Row.Num() > 1)
		{
			Texts.Add(Row[0], Row[1]);
		}
	}
	// What is shown in the panel: every sign and every line somebody says, in the columns of both twins.
	TSet<FString> Keys;
	for (const TPair<FString, FString>& Entry : Texts)
	{
		if (Entry.Key.StartsWith(TEXT("Sign.")))
		{
			Keys.Add(Entry.Key);
		}
	}
	const TArray<TArray<FString>> Lines = ReadRows(TEXT("Dialogues.csv"));
	for (int32 Row = 1; Row < Lines.Num(); ++Row)
	{
		if (Lines[Row].Num() > 6)
		{
			Keys.Add(Lines[Row][5]);
			Keys.Add(Lines[Row][6]);
		}
	}
	if (!TestTrue(TEXT("There are signs and lines"), Keys.Num() > 20))
	{
		return false;
	}

	const Ceniza::FPageRules Rules;
	// Characters that fit a line of the panel with the normal text and with the largest, roughly.
	for (const int32 Width : {84, 52})
	{
		const auto Fits = [Width](const FString& Line) { return Line.Len() <= Width; };
		for (const FString& Key : Keys)
		{
			const FString Text = Texts.FindRef(Key);
			if (!TestFalse(FString::Printf(TEXT("%s has its text"), *Key), Text.IsEmpty()))
			{
				continue;
			}
			TArray<FString> Shown;
			for (const Ceniza::FTextPage& Page : Ceniza::PaginateText(Text, Fits))
			{
				TestTrue(FString::Printf(TEXT("%s: three lines at most"), *Key), Page.Lines.Num() <= Rules.MaxLines);
				TestTrue(FString::Printf(TEXT("%s: the characters of a page"), *Key), Page.Join().Len() <= Rules.MaxChars);
				Shown.Add(Page.Join());
			}
			TArray<FString> Words;
			Text.ParseIntoArrayWS(Words);
			TestEqual(Key + TEXT(": no word lost or cut"), FString::Join(Shown, TEXT(" ")), FString::Join(Words, TEXT(" ")));
		}
	}

	const auto Normal = [](const FString& Line) { return Line.Len() <= 84; };
	TestEqual(TEXT("The long sign takes two pages"), Ceniza::PaginateText(Texts.FindRef(TEXT("Sign.Bloques")), Normal).Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaPanelDrawingsTest, "CenizaYLuz.Data.Panels.EveryDrawingIsImported", PanelTestFlags)

bool FCenizaPanelDrawingsTest::RunTest(const FString& Parameters)
{
	using CenizaUiArt::EArt;
	for (int32 Index = 0; Index < static_cast<int32>(EArt::Count); ++Index)
	{
		const FString Name = FString::Printf(TEXT("T_UI_%s"), CenizaUiArt::TextureName(static_cast<EArt>(Index)));
		const FString Path = FString::Printf(TEXT("/Game/UI/Textures/%s.%s"), *Name, *Name);
		TestNotNull(Name, LoadObject<UTexture2D>(nullptr, *Path));
	}

	const FName None;
	TestTrue(TEXT("First temple"), CenizaPanelParts::ItemArt(Ceniza::EItemType::Temple, None, 1) == EArt::Temple);
	TestTrue(TEXT("Last temple"), CenizaPanelParts::ItemArt(Ceniza::EItemType::Temple, None, 5) == EArt::Temple5);
	TestTrue(TEXT("A level past the last keeps the last"), CenizaPanelParts::ItemArt(Ceniza::EItemType::Temple, None, 9) == EArt::Temple5);
	TestTrue(TEXT("The seal"), CenizaPanelParts::ItemArt(Ceniza::EItemType::Key, TEXT("SealLight"), 0) == EArt::SealLight);
	TestTrue(TEXT("The key"), CenizaPanelParts::ItemArt(Ceniza::EItemType::Key, TEXT("KeyClaro"), 0) == EArt::KeyClaro);

	// Every talisman of the data has a drawing of its own.
	const TPair<const TCHAR*, EArt> Talismans[] = {{TEXT("Talisman"), EArt::Talisman}, {TEXT("SparkAmulet"), EArt::SparkAmulet},
		{TEXT("FirmStone"), EArt::FirmStone}, {TEXT("SeekerPendant"), EArt::SeekerPendant}, {TEXT("EchoSeal"), EArt::EchoSeal},
		{TEXT("BreakShard"), EArt::BreakShard}};
	for (const TPair<const TCHAR*, EArt>& Talisman : Talismans)
	{
		TestTrue(Talisman.Key, CenizaPanelParts::ItemArt(Ceniza::EItemType::Special, Talisman.Key, 0) == Talisman.Value);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaUniqueTypeNamesTest, "CenizaYLuz.Data.Code.UniqueTypeNames", PanelTestFlags)

bool FCenizaUniqueTypeNamesTest::RunTest(const FString& Parameters)
{
	// Two types of the same name in the global namespace link without a word and then share their constructors: a crash.
	TArray<FString> Headers;
	IFileManager::Get().FindFilesRecursive(Headers, *FPaths::Combine(FPaths::ProjectDir(), TEXT("Source")), TEXT("*.h"), true, false);
	if (!TestTrue(TEXT("The headers are found"), Headers.Num() > 20))
	{
		return false;
	}
	// A definition at the start of a line: what is indented lives in a namespace or a type, and a ';' only declares.
	const FRegexPattern Definition(TEXT("(?m)^(?:struct|class)\\s+(?:\\w+_API\\s+)?(\\w+)\\b(?![^\\n{]*;)"));
	TMap<FString, FString> Seen;
	for (const FString& Header : Headers)
	{
		FString Content;
		if (!FFileHelper::LoadFileToString(Content, *Header))
		{
			continue;
		}
		Content.ReplaceInline(TEXT("\r\n"), TEXT("\n"));
		FRegexMatcher Matcher(Definition, Content);
		while (Matcher.FindNext())
		{
			const FString Name = Matcher.GetCaptureGroup(1);
			const FString* First = Seen.Find(Name);
			TestNull(FString::Printf(TEXT("%s is defined once (%s)"), *Name, *FPaths::GetCleanFilename(Header)), First);
			Seen.Add(Name, Header);
		}
	}
	TestTrue(TEXT("Types were read"), Seen.Num() > 20);
	return true;
}

#endif
