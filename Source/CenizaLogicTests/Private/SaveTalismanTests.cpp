#include "CenizaSave.h"
#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaWorldTest;

namespace
{
	/** A version 2 game as the build before the talismans wrote it: one talisman, carried or not. */
	FString Version2(int32 Embers, const TCHAR* Extra = TEXT(""))
	{
		return FString::Printf(TEXT("version=2\ncharacter=Ciro\nzone=Woods\nentry=Clearing\nbeacon=B.Clearing\nhealth=11\n"
									"item.Sparks=167\nitem.Potion=4\nitem.Temple=4\nitem.HeartFragment=2\nitem.KeyClaro=0\n"
									"item.Talisman=%d\nchests=C.Temple,C.Potion\npuzzles=P.Seq\ngates=G.Seq\nflags=BladeTaken\n"
									"abilities=\nbosses=\n%send=1\n"),
			Embers, Extra);
	}

	/** A version 3 game that owns every talisman, with the given list of worn ones. */
	FString Version3(const FGameCatalog& Catalog, const FString& Worn)
	{
		FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
		for (const FItemDef& Item : Catalog.Items)
		{
			if (Item.Type == EItemType::Special)
			{
				Progress.Inventory.Set(Item, 1);
			}
		}
		return SerializeProgress(Progress, Catalog)
			.Replace(TEXT("equipped_talismans=\n"), *(TEXT("equipped_talismans=") + Worn + TEXT("\n")));
	}
} // namespace

CENIZA_WORLD_TEST(FSaveTalismanRoundTripTest, "CenizaYLuz.Logic.Save.Talismans.WornOnesAreKeptInOrder")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FString Text = Version3(Catalog, TEXT("EchoSeal,FirmStone"));
	const FSaveParseResult Result = ParseProgress(Text, Catalog);
	TestTrue(TEXT("Clean"), !Result.bWasCorrupt && !Result.bMigrated && Result.RepairedFields == 0);
	TestTrue(TEXT("In order"), Result.Progress.Talismans == TArray<FName>({ItemIds::EchoSeal, ItemIds::FirmStone}));
	TestEqual(TEXT("Written the same"), SerializeProgress(Result.Progress, Catalog), Text);
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanEmptyTest, "CenizaYLuz.Logic.Save.Talismans.NoneWornIsNotDamage")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FString Text = SerializeProgress(NewProgress(Catalog, TEXT("Alba")), Catalog);
	TestTrue(TEXT("Written empty"), Text.Contains(TEXT("\nequipped_talismans=\n")));
	const FSaveParseResult Result = ParseProgress(Text, Catalog);
	TestTrue(TEXT("Clean"), Result.RepairedFields == 0 && Result.Progress.Talismans.IsEmpty());
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanMissingKeyTest, "CenizaYLuz.Logic.Save.Talismans.AMissingListIsRepaired")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FString Text = Version3(Catalog, TEXT("")).Replace(TEXT("equipped_talismans=\n"), TEXT(""));
	const FSaveParseResult Result = ParseProgress(Text, Catalog);
	TestTrue(TEXT("Still a game"), !Result.bWasCorrupt && Result.Progress.Talismans.IsEmpty());
	TestEqual(TEXT("Counted"), Result.RepairedFields, 1);
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanNotOwnedTest, "CenizaYLuz.Logic.Save.Talismans.OneNotOwnedIsDropped")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FString Text = SerializeProgress(NewProgress(Catalog, TEXT("Alba")), Catalog)
							 .Replace(TEXT("equipped_talismans=\n"), TEXT("equipped_talismans=SparkAmulet,Talisman\n"));
	const FSaveParseResult Result = ParseProgress(Text, Catalog);
	TestTrue(TEXT("Nothing worn"), !Result.bWasCorrupt && Result.Progress.Talismans.IsEmpty());
	TestEqual(TEXT("Both counted"), Result.RepairedFields, 2);
	TestEqual(TEXT("And not given"), CountOf(Result.Progress, TEXT("SparkAmulet")), 0);
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanRepeatedTest, "CenizaYLuz.Logic.Save.Talismans.ARepeatedOneCountsOnce")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FSaveParseResult Result = ParseProgress(Version3(Catalog, TEXT("EchoSeal,echoseal")), Catalog);
	TestEqual(TEXT("Once"), Result.Progress.Talismans.Num(), 1);
	TestEqual(TEXT("Counted"), Result.RepairedFields, 1);
	TestTrue(TEXT("A copy is kept"), Result.NeedsBackup());
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanThirdTest, "CenizaYLuz.Logic.Save.Talismans.AThirdOneIsDropped")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FSaveParseResult Result = ParseProgress(Version3(Catalog, TEXT("Talisman,SparkAmulet,FirmStone,BreakShard")), Catalog);
	TestTrue(TEXT("The first two"), Result.Progress.Talismans == TArray<FName>({ItemIds::Talisman, ItemIds::SparkAmulet}));
	TestEqual(TEXT("Two counted"), Result.RepairedFields, 2);
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanUnknownTest, "CenizaYLuz.Logic.Save.Talismans.WhatIsNotATalismanIsDropped")
{
	const FGameCatalog Catalog = MakeCatalog();
	for (const TCHAR* Value : {TEXT("Potion"), TEXT("Sparks"), TEXT("Cheat"), TEXT("Talisman_0"), TEXT("../../Talisman"),
			 TEXT("..\\..\\secret"), TEXT("Talisman;SparkAmulet")})
	{
		const FSaveParseResult Result = ParseProgress(Version3(Catalog, Value), Catalog);
		TestTrue(FString::Printf(TEXT("%s: not worn"), Value), !Result.bWasCorrupt && Result.Progress.Talismans.IsEmpty());
		TestEqual(FString::Printf(TEXT("%s: counted"), Value), Result.RepairedFields, 1);
	}
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanTypesTest, "CenizaYLuz.Logic.Save.Talismans.WrongTypesAreDropped")
{
	const FGameCatalog Catalog = MakeCatalog();
	for (const TCHAR* Value : {TEXT("1"), TEXT("true"), TEXT("-3"), TEXT("nan"), TEXT("[Talisman]"), TEXT("{\"id\":\"Talisman\"}")})
	{
		const FSaveParseResult Result = ParseProgress(Version3(Catalog, Value), Catalog);
		TestTrue(
			FString::Printf(TEXT("%s"), Value), !Result.bWasCorrupt && Result.Progress.Talismans.IsEmpty() && Result.RepairedFields > 0);
	}
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanHugeListTest, "CenizaYLuz.Logic.Save.Talismans.AHugeListIsNotSplit")
{
	const FGameCatalog Catalog = MakeCatalog();
	FString Long = TEXT("Talisman");
	for (int32 Index = 0; Index < 4000; ++Index)
	{
		Long += TEXT(",Talisman");
	}
	const FSaveParseResult Result = ParseProgress(Version3(Catalog, Long), Catalog);
	TestTrue(TEXT("Dropped whole"), !Result.bWasCorrupt && Result.Progress.Talismans.IsEmpty());
	TestEqual(TEXT("Counted once, not once per entry"), Result.RepairedFields, 1);
	const FString Edge = FString::ChrN(SaveMaxTalismanListLength + 1, TEXT('a'));
	TestEqual(TEXT("Over the limit"), ParseProgress(Version3(Catalog, Edge), Catalog).RepairedFields, 1);
	const FString TooBig = Version3(Catalog, FString::ChrN(SaveMaxRawLength, TEXT(',')));
	TestTrue(TEXT("A file over the limit is corrupt"), ParseProgress(TooBig, Catalog).bWasCorrupt);
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanControlCharsTest, "CenizaYLuz.Logic.Save.Talismans.ControlCharactersAreCorrupt")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FString Worn = FString::Printf(TEXT("Talisman%c"), 1);
	TestTrue(TEXT("Corrupt"), ParseProgress(Version3(Catalog, Worn), Catalog).bWasCorrupt);
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanFromV2Test, "CenizaYLuz.Logic.Save.Talismans.Version2WithEmbersComesWearingIt")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FSaveParseResult Result = ParseProgress(Version2(1), Catalog);
	TestTrue(TEXT("Migrated"), Result.bMigrated && !Result.bWasCorrupt && Result.SourceVersion == 2);
	TestEqual(TEXT("Not damaged"), Result.RepairedFields, 0);
	TestTrue(TEXT("Worn"), Result.Progress.Talismans == TArray<FName>({ItemIds::Talisman}));
	TestEqual(TEXT("And works as before"), DodgeCooldownFactor(Result.Progress, Catalog), 0.75);
	TestTrue(TEXT("The old file is kept"), Result.NeedsBackup());
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanFromV2BareTest, "CenizaYLuz.Logic.Save.Talismans.Version2WithoutEmbersWearsNothing")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FSaveParseResult Result = ParseProgress(Version2(0), Catalog);
	TestTrue(TEXT("Clean"), !Result.bWasCorrupt && Result.RepairedFields == 0 && Result.Progress.Talismans.IsEmpty());
	for (const TCHAR* Id : {TEXT("SparkAmulet"), TEXT("FirmStone"), TEXT("SeekerPendant"), TEXT("EchoSeal"), TEXT("BreakShard")})
	{
		TestEqual(FString::Printf(TEXT("%s not had"), Id), CountOf(Result.Progress, Id), 0);
	}
	TestTrue(TEXT("The rest kept"), GetSparks(Result.Progress, Catalog) == 167 && Result.Progress.Quarters == 11 &&
										CountOf(Result.Progress, TEXT("Potion")) == 4 && TempleLevel(Result.Progress, Catalog) == 4);
	const FSaveParseResult Again = ParseProgress(SerializeProgress(Result.Progress, Catalog), Catalog);
	TestTrue(TEXT("Saved as version 3 it stays"), !Again.bMigrated && Again.RepairedFields == 0 && Again.Progress == Result.Progress);
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanFromV1Test, "CenizaYLuz.Logic.Save.Talismans.Version1GoesThroughBothSteps")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FString Old = Version2(1).Replace(TEXT("version=2"), TEXT("version=1")).Replace(TEXT("abilities=\nbosses=\n"), TEXT(""));
	const FSaveParseResult Result = ParseProgress(Old, Catalog);
	TestTrue(TEXT("Migrated from 1"), Result.bMigrated && !Result.bWasCorrupt && Result.SourceVersion == 1);
	TestEqual(TEXT("Not damaged"), Result.RepairedFields, 0);
	TestTrue(TEXT("Embers worn"), Result.Progress.Talismans == TArray<FName>({ItemIds::Talisman}));
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanForgedV2Test, "CenizaYLuz.Logic.Save.Talismans.AnOldFileCannotBringNewOnes")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FString Forged = Version2(0, TEXT("item.SparkAmulet=1\nitem.BreakShard=1\nequipped_talismans=SparkAmulet,BreakShard\n"));
	const FSaveParseResult Result = ParseProgress(Forged, Catalog);
	TestTrue(TEXT("Read"), !Result.bWasCorrupt);
	TestTrue(TEXT("Nothing taken"), Result.Progress.Talismans.IsEmpty() && CountOf(Result.Progress, TEXT("SparkAmulet")) == 0 &&
										CountOf(Result.Progress, TEXT("BreakShard")) == 0);
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanOddEmbersTest, "CenizaYLuz.Logic.Save.Talismans.ABadCountOfEmbersWearsNothing")
{
	const FGameCatalog Catalog = MakeCatalog();
	for (const TCHAR* Line : {TEXT("item.Talisman=99999999999"), TEXT("item.Talisman=-1"), TEXT("item.Talisman=yes")})
	{
		const FSaveParseResult Result = ParseProgress(Version2(0).Replace(TEXT("item.Talisman=0"), Line), Catalog);
		TestTrue(Line, !Result.bWasCorrupt && Result.Progress.Talismans.IsEmpty() && Result.RepairedFields == 1);
	}
	// More than there can be is brought down to the one, and worn.
	const FSaveParseResult Many = ParseProgress(Version2(0).Replace(TEXT("item.Talisman=0"), TEXT("item.Talisman=7")), Catalog);
	TestTrue(TEXT("One, worn"), Many.Progress.Talismans.Num() == 1 && CountOf(Many.Progress, TEXT("Talisman")) == 1);
	return true;
}

CENIZA_WORLD_TEST(FSaveTalismanCutTest, "CenizaYLuz.Logic.Save.Talismans.ACutOldFileIsStillCorrupt")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FSaveParseResult Result = ParseProgress(Version2(1).Replace(TEXT("end=1\n"), TEXT("")), Catalog);
	TestTrue(TEXT("Corrupt"), Result.bWasCorrupt && Result.Progress == NewProgress(Catalog, TEXT("Alba")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
