#include "HAL/FileManager.h"
#include "Internationalization/Regex.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/Csv/CsvParser.h"

#include "CenizaContrast.h"
#include "CenizaTextFormat.h"

#include "UI/CenizaUiStyle.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags InterfaceTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** The first column of a CSV of Data/, without its header. */
	TArray<FString> ReadKeys(const FString& Path)
	{
		TArray<FString> Keys;
		FString Content;
		if (!FFileHelper::LoadFileToString(Content, *Path))
		{
			return Keys;
		}
		const FCsvParser Parser(MoveTemp(Content));
		const FCsvParser::FRows& Rows = Parser.GetRows();
		for (int32 Row = 1; Row < Rows.Num(); ++Row)
		{
			if (Rows[Row].Num() > 0 && Rows[Row][0] && *Rows[Row][0])
			{
				Keys.Add(Rows[Row][0]);
			}
		}
		return Keys;
	}

	/** Dotted literals that are not text keys: names of files. */
	bool IsFileName(const FString& Literal)
	{
		const FString Extension = FPaths::GetExtension(Literal);
		return Extension == TEXT("txt") || Extension == TEXT("sav") || Extension == TEXT("json") || Extension == TEXT("csv") ||
			   Extension == TEXT("png");
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaPlaceNamesTest, "CenizaYLuz.Data.Interface.PlaceNames", InterfaceTestFlags)

bool FCenizaPlaceNamesTest::RunTest(const FString& Parameters)
{
	FString Content;
	const FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), TEXT("Texts.csv"));
	if (!TestTrue(TEXT("Data/Texts.csv can be read"), FFileHelper::LoadFileToString(Content, *Path)))
	{
		return false;
	}
	const FCsvParser Parser(MoveTemp(Content));
	TMap<FString, FString> Texts;
	for (const TArray<const TCHAR*>& Row : Parser.GetRows())
	{
		if (Row.Num() > 1)
		{
			Texts.Add(Row[0], Row[1]);
		}
	}

	// Where each place leads to, as it has to read with its article.
	const TMap<FString, FString> Expected = {{TEXT("Lumbre"), TEXT("Ir a Lumbre")}, {TEXT("Bosque"), TEXT("Ir al Bosque de Luciérnagas")},
		{TEXT("Cienaga"), TEXT("Ir a la Ciénaga de Ecos")}, {TEXT("Cueva"), TEXT("Ir a la Cueva de Prisma")},
		{TEXT("Fortaleza"), TEXT("Ir a la Fortaleza del Eclipse")}, {TEXT("Arena"), TEXT("Ir a la Arena de práctica")}};
	const FString GoTo = Texts.FindRef(TEXT("Travel.GoTo"));

	int32 Places = 0;
	for (const TPair<FString, FString>& Entry : Texts)
	{
		if (!Entry.Key.StartsWith(TEXT("Zone.")) || !Entry.Key.EndsWith(TEXT(".Name")))
		{
			continue;
		}
		++Places;
		const FString Zone = Entry.Key.Mid(5, Entry.Key.Len() - 10);
		const FString To = Texts.FindRef(Ceniza::PlaceFormKey(FName(*Entry.Key), Ceniza::EPlaceForm::To).ToString());
		const FString The = Texts.FindRef(Ceniza::PlaceFormKey(FName(*Entry.Key), Ceniza::EPlaceForm::The).ToString());
		TestTrue(FString::Printf(TEXT("%s: its form after a preposition ends with its name"), *Zone), To.EndsWith(Entry.Value));
		TestTrue(FString::Printf(TEXT("%s: its form with an article ends with its name"), *Zone), The.EndsWith(Entry.Value));
		const FString* Wanted = Expected.Find(Zone);
		if (TestNotNull(FString::Printf(TEXT("%s: the test knows how its way reads"), *Zone), Wanted))
		{
			TestEqual(Zone, GoTo.Replace(TEXT("{0}"), *To), *Wanted);
		}
	}
	TestEqual(TEXT("Places"), Places, Expected.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaTextKeysTest, "CenizaYLuz.Data.Interface.TextKeys", InterfaceTestFlags)

bool FCenizaTextKeysTest::RunTest(const FString& Parameters)
{
	const FString Data = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"));
	const TArray<FString> Keys = ReadKeys(FPaths::Combine(Data, TEXT("Texts.csv")));
	if (!TestTrue(TEXT("Data/Texts.csv has keys"), Keys.Num() > 0))
	{
		return false;
	}

	TSet<FString> Known;
	TSet<FString> Sections;
	for (const FString& Key : Keys)
	{
		bool bRepeated = false;
		Known.Add(Key, &bRepeated);
		TestFalse(FString::Printf(TEXT("Key written twice in Texts.csv: %s"), *Key), bRepeated);
		FString Section;
		if (Key.Split(TEXT("."), &Section, nullptr))
		{
			Sections.Add(Section);
		}
	}

	// Rows of the other tables share some section names (Enemy, Shop...): their names are not texts.
	TSet<FString> OtherRows;
	TArray<FString> Tables;
	IFileManager::Get().FindFiles(Tables, *FPaths::Combine(Data, TEXT("*.csv")), true, false);
	for (const FString& Table : Tables)
	{
		if (Table != TEXT("Texts.csv"))
		{
			OtherRows.Append(ReadKeys(FPaths::Combine(Data, Table)));
		}
	}

	// Every dotted literal of the game's own code that starts like a text key is one, and has to exist.
	const FRegexPattern Pattern(TEXT("\"([A-Z][A-Za-z0-9]*(?:\\.[A-Za-z0-9_]+)+)\""));
	int32 Found = 0;
	for (const TCHAR* Module : {TEXT("CenizaYLuz"), TEXT("CenizaLogic")})
	{
		const FString Root = FPaths::Combine(FPaths::ProjectDir(), TEXT("Source"), Module);
		TArray<FString> Files;
		IFileManager::Get().FindFilesRecursive(Files, *Root, TEXT("*.cpp"), true, false, false);
		IFileManager::Get().FindFilesRecursive(Files, *Root, TEXT("*.h"), true, false, false);
		for (const FString& File : Files)
		{
			// Tests write made up keys on purpose.
			const FString Name = FPaths::GetBaseFilename(File);
			if (Name.Contains(TEXT("Test")))
			{
				continue;
			}
			FString Code;
			if (!FFileHelper::LoadFileToString(Code, *File))
			{
				AddError(FString::Printf(TEXT("Could not read %s"), *File));
				continue;
			}
			FRegexMatcher Matcher(Pattern, Code);
			while (Matcher.FindNext())
			{
				const FString Literal = Matcher.GetCaptureGroup(1);
				FString Section;
				Literal.Split(TEXT("."), &Section, nullptr);
				if (!Sections.Contains(Section) || OtherRows.Contains(Literal) || IsFileName(Literal))
				{
					continue;
				}
				++Found;
				TestTrue(FString::Printf(TEXT("%s uses a text key that does not exist: %s"), *Name, *Literal), Known.Contains(Literal));
			}
		}
	}
	TestTrue(TEXT("The code uses text keys (the search works)"), Found > 50);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaInterfaceTokensTest, "CenizaYLuz.Data.Interface.Tokens", InterfaceTestFlags)

bool FCenizaInterfaceTokensTest::RunTest(const FString& Parameters)
{
	using namespace CenizaUi;

	const auto Readable = [this](const TCHAR* Name, const FLinearColor& Text, const FLinearColor& Background)
	{
		const double Ratio = Ceniza::ContrastRatio(Text, Background);
		TestTrue(FString::Printf(TEXT("%s: %.2f:1 is at least 4.5:1"), Name, Ratio), Ratio >= 4.5);
	};

	// Every text colour over the three backgrounds it can have.
	const TPair<const TCHAR*, FLinearColor> Texts[] = {{TEXT("Cream"), Color::Cream()}, {TEXT("Mist"), Color::Mist()},
		{TEXT("Muted"), Color::Muted()}, {TEXT("Light"), Color::Light()}, {TEXT("AlbaText"), Color::AlbaText()},
		{TEXT("CiroText"), Color::CiroText()}, {TEXT("Village"), Color::ZoneVillage()}, {TEXT("Woods"), Color::ZoneWoods()},
		{TEXT("Swamp"), Color::ZoneSwamp()}, {TEXT("Cave"), Color::ZoneCave()}, {TEXT("Danger"), Color::Danger()},
		{TEXT("Good"), Color::Good()}};
	for (const TPair<const TCHAR*, FLinearColor>& Text : Texts)
	{
		Readable(Text.Key, Text.Value, Color::Ink());
		Readable(Text.Key, Text.Value, Color::Panel(1.0f));
		Readable(Text.Key, Text.Value, Color::PanelHigh());
	}
	Readable(TEXT("Ink on the focus plate"), Color::Ink(), Color::Light());
	Readable(TEXT("Cream on Alba"), Color::Cream(), Color::Alba());
	Readable(TEXT("Cream on Ciro"), Color::Cream(), Color::Ciro());

	// Sizes: a table per setting, and the smallest text never under 18 real pixels at the smallest scale.
	TestEqual(TEXT("Button, normal"), TextPx(ETextStyle::Button, Ceniza::ETextSize::Normal), 32.0f);
	TestEqual(TEXT("Label, extra large"), TextPx(ETextStyle::Label, Ceniza::ETextSize::ExtraLarge), 40.0f);
	TestEqual(TEXT("Row height, normal"), RowHeight(Ceniza::ETextSize::Normal), 64.0f);
	TestEqual(TEXT("Row height, large"), RowHeight(Ceniza::ETextSize::Large), 74.0f);
	TestEqual(TEXT("Row height, extra large"), RowHeight(Ceniza::ETextSize::ExtraLarge), 84.0f);
	TestTrue(TEXT("The smallest text is at least 18 real pixels"), TextPx(ETextStyle::Label, Ceniza::ETextSize::Normal) * 0.91f >= 18.0f);

	const FMotion Reduced = GetMotion(true);
	TestEqual(TEXT("Reduced motion: the focus moves at once"), Reduced.Focus, 0.0f);
	TestEqual(TEXT("Reduced motion: nothing travels"), Reduced.Slide, 0.0f);
	TestTrue(TEXT("Reduced motion: panels still fade"), Reduced.Open > 0.0f);
	return true;
}

#endif
