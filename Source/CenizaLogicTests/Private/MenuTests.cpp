#include "CenizaMenu.h"
#include "CenizaWorld.h"
#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaWorldTest;

namespace
{
	bool EveryMap(FName)
	{
		return true;
	}

	FProgress MenuGame(const FGameCatalog& Catalog)
	{
		FProgress Progress = NewProgress(Catalog, TEXT("Ciro"));
		AddSparks(Progress, Catalog, 320);
		return Progress;
	}
} // namespace

CENIZA_WORLD_TEST(FMenuSummaryNoFileTest, "CenizaYLuz.Logic.Menu.SummaryWithoutASave")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FSaveParseResult Parse = ParseProgress(FString(), Catalog);
	const FSaveSummary Summary = SummarizeSave(false, Parse, Catalog, &EveryMap);
	TestTrue(TEXT("No game"), Summary.State == ESaveState::None);
	TestTrue(TEXT("Nothing to name"), Summary.Character.IsNone() && Summary.Zone.IsNone());
	return true;
}

CENIZA_WORLD_TEST(FMenuSummaryGameTest, "CenizaYLuz.Logic.Menu.SummaryMatchesTheSave")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FProgress Progress = MenuGame(Catalog);
	const FSaveParseResult Parse = ParseProgress(SerializeProgress(Progress, Catalog), Catalog);
	const FSaveSummary Summary = SummarizeSave(true, Parse, Catalog, &EveryMap);
	TestTrue(TEXT("Ready"), Summary.State == ESaveState::Ready);
	TestEqual(TEXT("Character"), Summary.Character, FName(TEXT("Ciro")));
	TestEqual(TEXT("Zone"), Summary.Zone, Progress.Place.Zone);
	TestEqual(TEXT("Hearts"), Summary.Hearts, MaxHearts(Progress, Catalog));
	TestEqual(TEXT("Sparks"), Summary.Sparks, 320);
	return true;
}

CENIZA_WORLD_TEST(FMenuSummaryDamagedTest, "CenizaYLuz.Logic.Menu.SummaryOfADamagedSave")
{
	const FGameCatalog Catalog = MakeCatalog();
	for (const TCHAR* Text : {TEXT(""), TEXT("garbage"), TEXT("version=99\nend=1\n"), TEXT("version=2\ncharacter=../Alba\n")})
	{
		const FSaveSummary Summary = SummarizeSave(true, ParseProgress(Text, Catalog), Catalog, &EveryMap);
		TestTrue(TEXT("Unreadable"), Summary.State == ESaveState::Unreadable);
		TestTrue(TEXT("Nothing to name"), Summary.Zone.IsNone() && Summary.Hearts == 0);
	}
	return true;
}

CENIZA_WORLD_TEST(FMenuSummaryNoMapTest, "CenizaYLuz.Logic.Menu.SummaryNamesTheZoneThatLoads")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = MenuGame(Catalog);
	const FName Start = Progress.Place.Zone;
	FName Other;
	for (const FZoneDef& Zone : Catalog.Zones)
	{
		if (Zone.Id != Start)
		{
			Other = Zone.Id;
			break;
		}
	}
	if (!TestFalse(TEXT("The catalog has two zones"), Other.IsNone()))
	{
		return false;
	}
	Progress.Place.Zone = Other;
	const FSaveParseResult Parse = ParseProgress(SerializeProgress(Progress, Catalog), Catalog);
	FProgress Loaded = Parse.Progress;
	const auto OnlyStart = [Start](FName Zone) { return Zone == Start; };
	LeaveMissingZone(Loaded, Catalog, OnlyStart);
	const FSaveSummary Summary = SummarizeSave(true, Parse, Catalog, OnlyStart);
	TestEqual(TEXT("Same zone as loading"), Summary.Zone, Loaded.Place.Zone);
	return true;
}

CENIZA_WORLD_TEST(FMenuDateTest, "CenizaYLuz.Logic.Menu.SaveDate")
{
	const FDateTime Now(2026, 12, 28, 9, 15, 0);
	const FSaveDate Today = DescribeSaveDate(FDateTime(2026, 12, 28, 0, 5, 0), Now);
	TestTrue(TEXT("Today"), Today.Day == ESaveDay::Today && Today.Hour == 0 && Today.Minute == 5);
	TestTrue(TEXT("Yesterday, though less than a day ago"),
		DescribeSaveDate(FDateTime(2026, 12, 27, 21, 40, 0), Now).Day == ESaveDay::Yesterday);
	const FSaveDate Older = DescribeSaveDate(FDateTime(2026, 12, 26, 21, 40, 0), Now);
	TestTrue(TEXT("Older"), Older.Day == ESaveDay::Other && Older.bThisYear && Older.DayOfMonth == 26 && Older.Month == 12);
	TestFalse(TEXT("Another year"), DescribeSaveDate(FDateTime(2025, 12, 28, 9, 15, 0), Now).bThisYear);
	// A few hours ahead (a clock change) is kept; more than a day is impossible, and so is a date before the game existed.
	TestTrue(TEXT("Slightly ahead"), DescribeSaveDate(Now + FTimespan::FromHours(2), Now).Day == ESaveDay::Today);
	TestTrue(TEXT("Far ahead"), DescribeSaveDate(Now + FTimespan::FromHours(25), Now).Day == ESaveDay::Hidden);
	TestTrue(TEXT("Before 2020"), DescribeSaveDate(FDateTime(2019, 12, 31, 23, 59, 0), Now).Day == ESaveDay::Hidden);
	TestTrue(TEXT("No timestamp"), DescribeSaveDate(FDateTime::MinValue(), Now).Day == ESaveDay::Hidden);
	TestTrue(TEXT("Absurd timestamp"), DescribeSaveDate(FDateTime::MaxValue(), Now).Day == ESaveDay::Hidden);
	return true;
}

CENIZA_WORLD_TEST(FMenuDriftTest, "CenizaYLuz.Logic.Menu.CameraDrift")
{
	TestEqual(TEXT("Starts centred"), GetMenuDrift(0.0), 0.0);
	double Lowest = 0.0;
	double Highest = 0.0;
	for (double Second = 0.0; Second <= MenuDriftPeriodSeconds; Second += 0.25)
	{
		Lowest = FMath::Min(Lowest, GetMenuDrift(Second));
		Highest = FMath::Max(Highest, GetMenuDrift(Second));
	}
	TestTrue(TEXT("At most one degree from end to end"), Highest - Lowest <= 1.0 + UE_DOUBLE_KINDA_SMALL_NUMBER);
	TestTrue(TEXT("It does move"), Highest - Lowest > 0.9);
	TestTrue(TEXT("A cycle is 40 s"), FMath::IsNearlyEqual(GetMenuDrift(7.0), GetMenuDrift(7.0 + 40.0), 1.e-9));
	return true;
}

CENIZA_WORLD_TEST(FMenuFrameLimitTest, "CenizaYLuz.Logic.Menu.FrameLimit")
{
	TestEqual(TEXT("No limit of the player's"), GetMenuFrameLimit(0), 60);
	TestEqual(TEXT("Above the menu's"), GetMenuFrameLimit(144), 60);
	TestEqual(TEXT("Below: the player's stays"), GetMenuFrameLimit(30), 30);
	TestEqual(TEXT("Nonsense counts as no limit"), GetMenuFrameLimit(-5), 60);
	return true;
}

#endif
