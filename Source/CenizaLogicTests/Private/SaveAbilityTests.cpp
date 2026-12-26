#include "CenizaAbilityTestWorld.h"
#include "CenizaReach.h"
#include "CenizaRng.h"
#include "CenizaSave.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

namespace
{
	/** Everything done: both abilities, the boss, every door but the sealed one. */
	FProgress Finished(const FGameCatalog& Catalog)
	{
		FProgress Progress = NewProgress(Catalog, TEXT("Ciro"));
		for (int32 Round = 0; Round < 32 && AdvancePlaythrough(Progress, Catalog); ++Round)
		{
		}
		RestAtBeacon(Progress, Catalog, TEXT("B.Far"), 3);
		return Progress;
	}

	/** The text of a game with the line of a key replaced (removed with an empty one). */
	FString WithLine(const FGameCatalog& Catalog, const FProgress& Progress, const TCHAR* Key, const FString& NewLine)
	{
		TArray<FString> Lines;
		SerializeProgress(Progress, Catalog).ParseIntoArrayLines(Lines);
		FString Text;
		for (const FString& Line : Lines)
		{
			const FString Kept = Line.StartsWith(FString(Key) + TEXT("="), ESearchCase::CaseSensitive) ? NewLine : Line;
			if (!Kept.IsEmpty())
			{
				Text += Kept + TEXT("\n");
			}
		}
		return Text;
	}

	FSaveParseResult Load(const FGameCatalog& Catalog, const FProgress& Progress)
	{
		return ParseProgress(SerializeProgress(Progress, Catalog), Catalog);
	}
} // namespace

CENIZA_WORLD_TEST(FSaveAbilityRoundTripTest, "CenizaYLuz.Logic.Save.KeepsAbilitiesBossesAndBrokenCrystal")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	const FProgress Progress = Finished(Catalog);
	const FString Text = SerializeProgress(Progress, Catalog);
	TestTrue(TEXT("Version 2"), Text.StartsWith(TEXT("version=2\n")));
	TestTrue(TEXT("Abilities are written"), Text.Contains(TEXT("\nabilities=")) && Text.Contains(TEXT("\nbosses=Guardian\n")));
	const FSaveParseResult Result = ParseProgress(Text, Catalog);
	TestTrue(TEXT("Same game"), !Result.bWasCorrupt && !Result.bMigrated && Result.Progress == Progress);
	TestEqual(TEXT("Nothing repaired"), Result.RepairedFields, 0);
	TestTrue(TEXT("Crystal stays broken"), Result.Progress.IsGateOpen(TEXT("G.Crystal")));
	return true;
}

CENIZA_WORLD_TEST(FSaveMigrationV1Test, "CenizaYLuz.Logic.Save.Version1GetsEmptyAbilities")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	const FString Old = TEXT("version=1\ncharacter=Alba\nzone=Marsh\nentry=Start\nbeacon=B.Marsh\nhealth=9\n"
							 "item.Sparks=33\nitem.Potion=0\nitem.Temple=1\nitem.HeartFragment=0\nitem.KeyClaro=0\n"
							 "item.Talisman=0\nchests=C.Marsh\npuzzles=P.Blocks\ngates=G.Shrine\nflags=BladeTaken\nend=1\n");
	const FSaveParseResult Result = ParseProgress(Old, Catalog);
	TestTrue(TEXT("Migrated, not corrupt"), Result.bMigrated && !Result.bWasCorrupt && Result.NeedsBackup());
	TestEqual(TEXT("From 1"), Result.SourceVersion, 1);
	TestEqual(TEXT("Nothing repaired"), Result.RepairedFields, 0);
	TestTrue(TEXT("No abilities nor bosses"), Result.Progress.Abilities.IsEmpty() && Result.Progress.Bosses.IsEmpty());
	TestTrue(TEXT("The rest kept"), Result.Progress.IsChestOpen(TEXT("C.Marsh")) && Result.Progress.IsGateOpen(TEXT("G.Shrine")) &&
										Result.Progress.Quarters == 9 && GetSparks(Result.Progress, Catalog) == 33);
	// A version 1 game that somehow names them: they are not taken.
	const FSaveParseResult Forged = ParseProgress(Old.Replace(TEXT("end=1"), TEXT("abilities=Dash\nbosses=Guardian\nend=1")), Catalog);
	TestTrue(TEXT("Still none"), Forged.Progress.Abilities.IsEmpty() && Forged.Progress.Bosses.IsEmpty());
	return true;
}

CENIZA_WORLD_TEST(FSaveFakeIdsTest, "CenizaYLuz.Logic.Save.MadeUpIdsAreDropped")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	const FProgress Progress = Finished(Catalog);
	const FSaveParseResult Abilities =
		ParseProgress(WithLine(Catalog, Progress, TEXT("abilities"), TEXT("abilities=Pulse,Dash,Flight,../../Dash")), Catalog);
	TestEqual(TEXT("The two real ones"), Abilities.Progress.Abilities.Num(), 2);
	TestTrue(TEXT("Counted"), Abilities.RepairedFields > 0);
	const FSaveParseResult Bosses =
		ParseProgress(WithLine(Catalog, Progress, TEXT("bosses"), TEXT("bosses=Regent,Guardian,Guardian")), Catalog);
	TestTrue(TEXT("Once"), Bosses.Progress.Bosses.Num() == 1 && Bosses.RepairedFields > 0);
	const FSaveParseResult Gates =
		ParseProgress(WithLine(Catalog, Progress, TEXT("gates"), TEXT("gates=G.Nothing,..\\..\\secret,G.Boss,G.Boss")), Catalog);
	TestFalse(TEXT("No invented gates"), Gates.Progress.IsGateOpen(TEXT("G.Nothing")));
	TestTrue(TEXT("Counted too"), Gates.RepairedFields > 0);
	return true;
}

CENIZA_WORLD_TEST(FSaveHugeTest, "CenizaYLuz.Logic.Save.HugeListsDoNotBreakIt")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	const FProgress Progress = Finished(Catalog);
	FString Long = TEXT("abilities=Pulse");
	for (int32 Index = 0; Index < 9000; ++Index)
	{
		Long += TEXT(",Dash");
	}
	const FSaveParseResult Many = ParseProgress(WithLine(Catalog, Progress, TEXT("abilities"), Long), Catalog);
	TestTrue(TEXT("Never more than the real ones"), Many.Progress.Abilities.Num() <= 2);
	FString Huge = TEXT("bosses=");
	while (Huge.Len() <= SaveMaxRawLength)
	{
		Huge += TEXT("Guardian,");
	}
	const FSaveParseResult TooBig = ParseProgress(WithLine(Catalog, Progress, TEXT("bosses"), Huge), Catalog);
	TestTrue(TEXT("Too long to be read"), TooBig.bWasCorrupt && TooBig.Progress.Abilities.IsEmpty());
	return true;
}

CENIZA_WORLD_TEST(FSaveNotNumbersTest, "CenizaYLuz.Logic.Save.NumbersThatAreNotFinite")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	const FProgress Progress = Finished(Catalog);
	for (const TCHAR* Value : {TEXT("nan"), TEXT("inf"), TEXT("-inf"), TEXT("1e308"), TEXT("99999999999999999999"), TEXT("-3")})
	{
		const FSaveParseResult Health =
			ParseProgress(WithLine(Catalog, Progress, TEXT("health"), FString(TEXT("health=")) + Value), Catalog);
		TestTrue(FString::Printf(TEXT("Health %s"), Value),
			!Health.bWasCorrupt && Health.Progress.Quarters >= 1 && Health.Progress.Quarters <= MaxQuarters(Health.Progress, Catalog));
		const FSaveParseResult Version =
			ParseProgress(WithLine(Catalog, Progress, TEXT("version"), FString(TEXT("version=")) + Value), Catalog);
		TestTrue(FString::Printf(TEXT("Version %s"), Value), Version.bWasCorrupt);
	}
	return true;
}

CENIZA_WORLD_TEST(FSaveDashWithoutCaveTest, "CenizaYLuz.Logic.Save.ADashNoShrineCouldTeachGoes")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	FProgress Progress = Finished(Catalog);
	// The prisms were never solved, yet it claims the Dash, the boss and to be past the crack.
	Progress.Puzzles.Remove(TEXT("P.Prism"));
	Progress.Gates.Remove(TEXT("G.Prisms"));
	const FSaveParseResult Result = Load(Catalog, Progress);
	TestTrue(TEXT("Repaired"), Result.RepairedFields > 0 && Result.NeedsBackup() && !Result.bWasCorrupt);
	TestFalse(TEXT("No Dash"), Result.Progress.HasAbility(AbilityIds::Dash));
	TestTrue(TEXT("Still the Pulse"), Result.Progress.HasAbility(AbilityIds::Pulse));
	TestTrue(TEXT("Nothing that needed it"),
		Result.Progress.Bosses.IsEmpty() && !Result.Progress.IsGateOpen(TEXT("G.Boss")) && !Result.Progress.IsGateOpen(TEXT("G.Crystal")));
	TestTrue(TEXT("Back on this side of the crack"), Result.Progress.Place == FPlace{TEXT("Cave"), TEXT("FromMarsh")});
	TestTrue(TEXT("And no beacon out of reach"), Result.Progress.Beacon.IsNone());
	TestTrue(TEXT("Chests are kept"), Result.Progress.Chests == Progress.Chests);
	return true;
}

CENIZA_WORLD_TEST(FSavePulseWithoutBlocksTest, "CenizaYLuz.Logic.Save.APulseNoShrineCouldTeachGoes")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	FProgress Progress = Finished(Catalog);
	Progress.Puzzles.Remove(TEXT("P.Blocks"));
	Progress.Gates.Remove(TEXT("G.Shrine"));
	const FSaveParseResult Result = Load(Catalog, Progress);
	TestTrue(TEXT("No abilities"), Result.Progress.Abilities.IsEmpty());
	TestTrue(TEXT("No torches nor prisms"), Result.Progress.Puzzles.IsEmpty() && !Result.Progress.IsGateOpen(TEXT("G.Torches")));
	TestTrue(TEXT("Back to the start"), Result.Progress.Place == FPlace{TEXT("Marsh"), TEXT("Start")});
	const FSaveParseResult Again = Load(Catalog, Result.Progress);
	TestEqual(TEXT("Once repaired it stays"), Again.RepairedFields, 0);
	return true;
}

CENIZA_WORLD_TEST(FSaveBossWithoutDashTest, "CenizaYLuz.Logic.Save.ABossBeatenWithoutTheDashGoes")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	FProgress Progress = Fresh(Catalog);
	Progress.Bosses = {BossIds::Guardian};
	Progress.Gates = {TEXT("G.Boss"), TEXT("G.Crystal"), TEXT("G.Sealed"), TEXT("G.Prisms")};
	const FSaveParseResult Result = Load(Catalog, Progress);
	TestTrue(TEXT("No boss"), Result.Progress.Bosses.IsEmpty());
	TestTrue(TEXT("Nor doors nothing opened"), Result.Progress.Gates.IsEmpty());
	TestTrue(TEXT("Counted"), Result.RepairedFields >= 5);
	return true;
}

CENIZA_WORLD_TEST(FSaveHostileTest, "CenizaYLuz.Logic.Save.RandomDamageAlwaysGivesAUsableGame")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	const FString Good = SerializeProgress(Finished(Catalog), Catalog);
	const TCHAR* const Pieces[] = {TEXT("="), TEXT(","), TEXT("\n"), TEXT("Dash"), TEXT("Guardian"), TEXT("Cave"), TEXT("Far"), TEXT("nan"),
		TEXT("-1"), TEXT("..\\"), TEXT("%s"), TEXT("version=1\n"), TEXT("end=1\n")};
	FRng Rng(19);
	for (int32 Try = 0; Try < 150; ++Try)
	{
		FString Text = Good;
		for (int32 Change = Rng.NextInt(1, 4); Change > 0 && !Text.IsEmpty(); --Change)
		{
			const int32 At = Rng.NextInt(0, Text.Len() - 1);
			Text.RemoveAt(At, FMath::Min(Rng.NextInt(0, 12), Text.Len() - At));
			Text.InsertAt(FMath::Min(At, Text.Len()), Pieces[Rng.NextInt(0, UE_ARRAY_COUNT(Pieces) - 1)]);
		}
		const FProgress Progress = ParseProgress(Text, Catalog).Progress;
		FReach Reach;
		FindReach(Catalog, Progress, Reach);
		if (!Reach.CanReach(Progress.Place) || (Progress.IsBossDefeated(BossIds::Guardian) && !Progress.HasAbility(AbilityIds::Dash)))
		{
			AddError(FString::Printf(TEXT("Try %d leaves an impossible game"), Try));
			return false;
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
