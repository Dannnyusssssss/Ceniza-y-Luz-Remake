#include "CenizaSave.h"
#include "CenizaRng.h"
#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaWorldTest;

namespace
{
	/** A game some way in, with something in every field. */
	FProgress PlayedGame(const FGameCatalog& Catalog)
	{
		FProgress Progress = NewProgress(Catalog, TEXT("Ciro"));
		TArray<FName> Opened;
		AddSparks(Progress, Catalog, 500);
		SetStoryFlag(Progress, Catalog, StoryFlags::BladeTaken, Opened);
		OpenChest(Progress, Catalog, TEXT("C.Fragment"));
		OpenChest(Progress, Catalog, TEXT("C.Potion"));
		OpenChest(Progress, Catalog, TEXT("C.Key"));
		Buy(Progress, Catalog, TEXT("Oren.Talisman"));
		Buy(Progress, Catalog, TEXT("Oren.Temple2"));
		SolvePuzzle(Progress, Catalog, TEXT("P.Seq"), Opened);
		RestAtBeacon(Progress, Catalog, TEXT("B.Clearing"), 3);
		Progress.Quarters = 11;
		return Progress;
	}

	/** The text of a played game with one line replaced (or removed, with an empty replacement). */
	FString Damaged(const FGameCatalog& Catalog, const TCHAR* Key, const TCHAR* NewLine)
	{
		TArray<FString> Lines;
		SerializeProgress(PlayedGame(Catalog), Catalog).ParseIntoArrayLines(Lines);
		FString Text;
		for (const FString& Line : Lines)
		{
			const bool bMatch = Line.StartsWith(FString(Key) + TEXT("="), ESearchCase::CaseSensitive);
			const FString Kept = bMatch ? FString(NewLine) : Line;
			if (!Kept.IsEmpty())
			{
				Text += Kept + TEXT("\n");
			}
		}
		return Text;
	}

	/** Test-only step: pretends version 0 called the sparks "money". */
	void MoneyToSparks(FSaveValues& Values)
	{
		FString Money;
		if (Values.RemoveAndCopyValue(TEXT("money"), Money))
		{
			Values.Add(TEXT("item.Sparks"), Money);
		}
	}
} // namespace

CENIZA_WORLD_TEST(FSaveRoundTripTest, "CenizaYLuz.Logic.Save.RoundTripKeepsEverything")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FProgress Progress = PlayedGame(Catalog);
	const FSaveParseResult Result = ParseProgress(SerializeProgress(Progress, Catalog), Catalog);
	TestFalse(TEXT("Not corrupt"), Result.bWasCorrupt);
	TestEqual(TEXT("Nothing repaired"), Result.RepairedFields, 0);
	TestFalse(TEXT("No backup needed"), Result.NeedsBackup());
	TestEqual(TEXT("Version"), Result.SourceVersion, SaveVersion);
	TestTrue(TEXT("Same progress"), Result.Progress == Progress);
	return true;
}

CENIZA_WORLD_TEST(FSaveStableTest, "CenizaYLuz.Logic.Save.SameProgressSameText")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FString First = SerializeProgress(PlayedGame(Catalog), Catalog);
	const FString Second = SerializeProgress(ParseProgress(First, Catalog).Progress, Catalog);
	TestEqual(TEXT("Identical"), First, Second);
	TestTrue(TEXT("Starts with the version"), First.StartsWith(TEXT("version=3\n")));
	TestTrue(TEXT("Ends with the end mark"), First.EndsWith(TEXT("end=1\n")));
	TestTrue(
		TEXT("Readable with Windows line breaks"), ParseProgress(First.Replace(TEXT("\n"), TEXT("\r\n")), Catalog).RepairedFields == 0);
	return true;
}

CENIZA_WORLD_TEST(FSaveNewGameTest, "CenizaYLuz.Logic.Save.NewGameRoundTrips")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	const FSaveParseResult Result = ParseProgress(SerializeProgress(Progress, Catalog), Catalog);
	TestTrue(TEXT("Same"), !Result.bWasCorrupt && Result.RepairedFields == 0 && Result.Progress == Progress);
	return true;
}

CENIZA_WORLD_TEST(FSaveCorruptTest, "CenizaYLuz.Logic.Save.UnreadableTextIsCorrupt")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FString Good = SerializeProgress(PlayedGame(Catalog), Catalog);
	const FString Cases[] = {FString(), TEXT("   \n\n"), TEXT("not a save"), TEXT("{\"version\":1}"),
		FString::Printf(TEXT("version=3\n%c%c\n"), 1, 2), FString::ChrN(SaveMaxRawLength + 1, TEXT('a')),
		Good.Replace(TEXT("version=3"), TEXT("version=4")), Good.Replace(TEXT("version=3"), TEXT("version=-1")),
		Good.Replace(TEXT("version=3"), TEXT("version=one")), Good.Replace(TEXT("version=3\n"), TEXT(""))};
	const FProgress Default = NewProgress(Catalog, TEXT("Alba"));
	for (const FString& Text : Cases)
	{
		const FSaveParseResult Result = ParseProgress(Text, Catalog);
		TestTrue(TEXT("Corrupt"), Result.bWasCorrupt);
		TestTrue(TEXT("Defaults"), Result.Progress == Default);
		TestTrue(TEXT("Keep a copy"), Result.NeedsBackup());
	}
	return true;
}

CENIZA_WORLD_TEST(FSaveTruncatedTest, "CenizaYLuz.Logic.Save.CutShortIsCorrupt")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FString Good = SerializeProgress(PlayedGame(Catalog), Catalog);
	for (int32 Length = 0; Length <= Good.Len() - 3; ++Length)
	{
		if (!ParseProgress(Good.Left(Length), Catalog).bWasCorrupt)
		{
			AddError(FString::Printf(TEXT("A save cut at %d characters was accepted"), Length));
			break;
		}
	}
	return true;
}

CENIZA_WORLD_TEST(FSaveNoCharacterTest, "CenizaYLuz.Logic.Save.WithoutAKnownCharacterThereIsNoGame")
{
	const FGameCatalog Catalog = MakeCatalog();
	TestTrue(TEXT("Missing"), ParseProgress(Damaged(Catalog, TEXT("character"), TEXT("")), Catalog).bWasCorrupt);
	TestTrue(TEXT("Stranger"), ParseProgress(Damaged(Catalog, TEXT("character"), TEXT("character=Nobody")), Catalog).bWasCorrupt);
	return true;
}

CENIZA_WORLD_TEST(FSaveNumbersTest, "CenizaYLuz.Logic.Save.NumbersAreKeptInRange")
{
	const FGameCatalog Catalog = MakeCatalog();
	struct FCase
	{
		const TCHAR* Key;
		const TCHAR* Line;
		const TCHAR* Item;
		int32 Expected;
	};
	const FCase Cases[] = {
		{TEXT("item.Sparks"), TEXT("item.Sparks=999999"), TEXT("Sparks"), 1000},
		{TEXT("item.Sparks"), TEXT("item.Sparks=-5"), TEXT("Sparks"), 0},
		{TEXT("item.Sparks"), TEXT("item.Sparks=1e9"), TEXT("Sparks"), 0},
		{TEXT("item.Potion"), TEXT("item.Potion=6"), TEXT("Potion"), 5},
		{TEXT("item.Temple"), TEXT("item.Temple=0"), TEXT("Temple"), 1},
		{TEXT("item.Temple"), TEXT(""), TEXT("Temple"), 1},
		{TEXT("item.Talisman"), TEXT("item.Talisman=99999999999"), TEXT("Talisman"), 0},
	};
	for (const FCase& Case : Cases)
	{
		const FSaveParseResult Result = ParseProgress(Damaged(Catalog, Case.Key, Case.Line), Catalog);
		TestFalse(Case.Line, Result.bWasCorrupt);
		TestEqual(Case.Line, CountOf(Result.Progress, Case.Item), Case.Expected);
		TestEqual(TEXT("One field repaired"), Result.RepairedFields, 1);
	}
	return true;
}

CENIZA_WORLD_TEST(FSaveHealthTest, "CenizaYLuz.Logic.Save.HealthIsNeverZeroNorAboveTheMaximum")
{
	const FGameCatalog Catalog = MakeCatalog();
	TestEqual(TEXT("Zero"), ParseProgress(Damaged(Catalog, TEXT("health"), TEXT("health=0")), Catalog).Progress.Quarters, 1);
	TestEqual(TEXT("Too much"), ParseProgress(Damaged(Catalog, TEXT("health"), TEXT("health=500")), Catalog).Progress.Quarters, 16);
	TestEqual(TEXT("Garbage"), ParseProgress(Damaged(Catalog, TEXT("health"), TEXT("health=x")), Catalog).Progress.Quarters, 16);
	return true;
}

CENIZA_WORLD_TEST(FSaveListsTest, "CenizaYLuz.Logic.Save.UnknownAndRepeatedIdsAreDropped")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FSaveParseResult Result = ParseProgress(Damaged(Catalog, TEXT("chests"), TEXT("chests=C.Key,C.Nope,C.Key,,C.Sparks")), Catalog);
	TestFalse(TEXT("Not corrupt"), Result.bWasCorrupt);
	TestEqual(TEXT("Two real chests"), Result.Progress.Chests.Num(), 2);
	TestEqual(TEXT("One unknown and one repeated"), Result.RepairedFields, 2);
	const FSaveParseResult Flags = ParseProgress(Damaged(Catalog, TEXT("flags"), TEXT("flags=Cheat")), Catalog);
	TestEqual(TEXT("Unknown flag dropped"), Flags.Progress.Flags.Num(), 0);
	return true;
}

CENIZA_WORLD_TEST(FSavePlaceTest, "CenizaYLuz.Logic.Save.BadPlacesGoSomewhereSafe")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FSaveParseResult Zone = ParseProgress(Damaged(Catalog, TEXT("zone"), TEXT("zone=Nowhere")), Catalog);
	TestTrue(TEXT("Start of the game"), Zone.Progress.Place == FPlace{TEXT("Village"), TEXT("Start")});
	const FSaveParseResult Entry = ParseProgress(Damaged(Catalog, TEXT("entry"), TEXT("entry=Nowhere")), Catalog);
	TestTrue(TEXT("First arrival of the zone"), Entry.Progress.Place == FPlace{TEXT("Woods"), TEXT("FromVillage")});
	const FSaveParseResult Beacon = ParseProgress(Damaged(Catalog, TEXT("beacon"), TEXT("beacon=B.Nope")), Catalog);
	TestTrue(TEXT("No beacon"), Beacon.Progress.Beacon.IsNone() && Beacon.RepairedFields == 1);
	return true;
}

CENIZA_WORLD_TEST(FSavePurchasesTest, "CenizaYLuz.Logic.Save.PurchasesAreChecked")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FSaveParseResult Over = ParseProgress(Damaged(Catalog, TEXT("bought.Oren.Talisman"), TEXT("bought.Oren.Talisman=7")), Catalog);
	TestEqual(TEXT("Clamped to the stock"), Over.Progress.Purchases.FindRef(TEXT("Oren.Talisman")), 1);
	const FSaveParseResult Unknown = ParseProgress(Damaged(Catalog, TEXT("bought.Oren.Talisman"), TEXT("bought.Oren.Nope=1")), Catalog);
	TestFalse(TEXT("Unknown row dropped"), Unknown.Progress.Purchases.Contains(TEXT("Oren.Nope")));
	TestEqual(TEXT("Counted"), Unknown.RepairedFields, 1);
	return true;
}

CENIZA_WORLD_TEST(FSaveExtraLinesTest, "CenizaYLuz.Logic.Save.ExtraLinesDoNotBreakTheGame")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FString Good = SerializeProgress(PlayedGame(Catalog), Catalog);
	const FSaveParseResult Result = ParseProgress(Good + TEXT("cheat=1\nnoise\nzone=Village\n"), Catalog);
	TestFalse(TEXT("Still a game"), Result.bWasCorrupt);
	TestEqual(TEXT("Unknown, meaningless and repeated"), Result.RepairedFields, 3);
	TestTrue(TEXT("The first value wins"), Result.Progress.Place.Zone == FName(TEXT("Woods")));
	return true;
}

CENIZA_WORLD_TEST(FSaveGateConsistencyTest, "CenizaYLuz.Logic.Save.LoadingReopensGatesOfSolvedPuzzles")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FSaveParseResult Result = ParseProgress(Damaged(Catalog, TEXT("gates"), TEXT("gates=")), Catalog);
	TestTrue(TEXT("Flag gate"), Result.Progress.IsGateOpen(TEXT("G.Blade")));
	TestTrue(TEXT("Puzzle gate"), Result.Progress.IsGateOpen(TEXT("G.Seq")));
	TestFalse(TEXT("Key gates stay shut"), Result.Progress.IsGateOpen(TEXT("G.Key")));
	return true;
}

CENIZA_WORLD_TEST(FSaveMigrationTest, "CenizaYLuz.Logic.Save.MigrationStepsAreApplied")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FString Old = Damaged(Catalog, TEXT("item.Sparks"), TEXT("money=123")).Replace(TEXT("version=3"), TEXT("version=0"));
	// An invented step before the real ones of the game.
	const FSaveMigrationStep Steps[] = {{0, &MoneyToSparks}, GetSaveMigrations()[0], GetSaveMigrations()[1]};
	const FSaveParseResult Result = ParseProgress(Old, Catalog, Steps);
	TestFalse(TEXT("Read"), Result.bWasCorrupt);
	TestTrue(TEXT("Migrated"), Result.bMigrated);
	TestTrue(TEXT("The old file is kept"), Result.NeedsBackup());
	TestEqual(TEXT("From version"), Result.SourceVersion, 0);
	TestEqual(TEXT("Value carried over"), CountOf(Result.Progress, TEXT("Sparks")), 123);
	TestTrue(TEXT("Without a step there is no way up"), ParseProgress(Old, Catalog).bWasCorrupt);
	TestEqual(TEXT("Two steps, from versions 1 and 2"), GetSaveMigrations().Num(), 2);
	TestTrue(TEXT("In order"), GetSaveMigrations()[0].From == 1 && GetSaveMigrations()[1].From == 2);
	return true;
}

CENIZA_WORLD_TEST(FSaveFuzzTest, "CenizaYLuz.Logic.Save.RandomDamageNeverGivesAnInvalidGame")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FString Good = SerializeProgress(PlayedGame(Catalog), Catalog);
	FRng Rng(2026);
	for (int32 Round = 0; Round < 500; ++Round)
	{
		FString Text = Good;
		for (int32 Change = Rng.NextInt(1, 6); Change > 0; --Change)
		{
			Text[Rng.NextInt(0, Text.Len() - 1)] = static_cast<TCHAR>(Rng.NextInt(32, 126));
		}
		const FProgress Progress = ParseProgress(Text, Catalog).Progress;
		const bool bSane = Catalog.Characters.Contains(Progress.Character) && Catalog.FindZone(Progress.Place.Zone) &&
						   Progress.Quarters >= 1 && Progress.Quarters <= MaxQuarters(Progress, Catalog) &&
						   GetSparks(Progress, Catalog) <= 1000 && TempleLevel(Progress, Catalog) <= 5;
		if (!bSane)
		{
			AddError(FString::Printf(TEXT("Round %d gave an invalid game"), Round));
			break;
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
