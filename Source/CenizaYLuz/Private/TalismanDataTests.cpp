#include "CenizaProgress.h"
#include "CenizaSave.h"
#include "CenizaSaveStorage.h"
#include "CenizaWorldData.h"
#include "CenizaZone.h"
#include "HAL/FileManager.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableCore.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

/* The talismans with the real data, and games written by the builds before them. */

namespace
{
	constexpr EAutomationTestFlags TalismanDataFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** A finished game in the exact layout the previous build wrote (version 2). */
	const TCHAR* const RealV2 = TEXT("version=2\ncharacter=Alba\nzone=Cueva\nentry=Medio\nbeacon=Cueva.Medio\nhealth=3\n")
		TEXT("item.Sparks=167\nitem.Potion=4\nitem.Temple=4\nitem.HeartFragment=2\nitem.KeyClaro=0\nitem.SealLight=0\nitem.Talisman=0\n")
			TEXT("chests=Bosque.Raiz,Bosque.Loma,Bosque.Alcoba,Bosque.Llave,Bosque.Claro,Bosque.Sello,Cienaga.Alcoba,Cienaga.Fragmento,")
				TEXT("Cienaga.Norte,Cueva.Sala,Cueva.Guardian\n")
					TEXT("puzzles=Bosque.Bloque,Bosque.Simbolos,Cienaga.Bloques,Cienaga.Antorchas,Cueva.Prismas\n")
						TEXT("gates=Lumbre.Portal,Bosque.Puerta,Bosque.Alcoba,Bosque.PuertaClaro,Bosque.Bruma,Cienaga.Alcoba,")
							TEXT("Cienaga.Puerta,Cueva.Sala,Cueva.Cristal,Cueva.Paso\n")
								TEXT("flags=BladeTaken\nabilities=Pulse,Dash\nbosses=Guardian\nend=1\n");

	/** A game of the first builds (version 1): no abilities nor bosses, and the talisman of then bought. */
	const TCHAR* const RealV1 = TEXT("version=1\ncharacter=Ciro\nzone=Bosque\nentry=Entrada\nbeacon=\nhealth=9\n")
		TEXT("item.Sparks=20\nitem.Potion=1\nitem.Temple=2\nitem.HeartFragment=0\nitem.KeyClaro=0\nitem.SealLight=0\nitem.Talisman=1\n")
			TEXT("chests=\npuzzles=\ngates=Lumbre.Portal\nflags=BladeTaken\nbought.Oren.Talisman=1\nend=1\n");

	bool LoadRules(FAutomationTestBase& Test, Ceniza::FGameCatalog& Out)
	{
		return Test.TestTrue(TEXT("The catalog builds from the imported data"), CenizaWorldData::LoadCatalog(Out));
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTalismanDataRulesTest, "CenizaYLuz.Data.Talisman.Numbers", TalismanDataFlags)
bool FTalismanDataRulesTest::RunTest(const FString& Parameters)
{
	Ceniza::FGameCatalog Catalog;
	if (!LoadRules(*this, Catalog))
	{
		return false;
	}
	const Ceniza::FTalismanRules& Rules = Catalog.Talismans;
	TestEqual(TEXT("Two slots"), Rules.Slots, 2);
	TestEqual(TEXT("Embers"), Rules.DodgeCooldownFactor, 0.75, 1.0e-4);
	TestTrue(TEXT("Amulet"), Catalog.Kit.Charges.Max + Rules.ChargeBonus == 4 && Rules.ChargeHitsPerCharge == 2);
	TestEqual(TEXT("Stone"), Rules.PotionGuardTime, 1.5, 1.0e-4);
	TestEqual(TEXT("Pendant"), Rules.SparkFactor, 1.35, 1.0e-4);
	TestEqual(TEXT("Seal"), Rules.CounterDamageFactor, 2.25, 1.0e-4);
	TestTrue(TEXT("Shard"), Rules.BreakArmorDownBonus == 3.0 && Rules.BreakStaggerBonus == 1.0);
	for (const FName Id : {Ceniza::ItemIds::Talisman, Ceniza::ItemIds::SparkAmulet, Ceniza::ItemIds::FirmStone,
			 Ceniza::ItemIds::SeekerPendant, Ceniza::ItemIds::EchoSeal, Ceniza::ItemIds::BreakShard})
	{
		TestTrue(FString::Printf(TEXT("%s is a talisman of the data"), *Id.ToString()), Ceniza::IsTalisman(Catalog, Id));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTalismanDataTextsTest, "CenizaYLuz.Data.Talisman.ChestAndBeaconTexts", TalismanDataFlags)
bool FTalismanDataTextsTest::RunTest(const FString& Parameters)
{
	using namespace Ceniza;
	FGameCatalog Catalog;
	const UStringTable* Texts = LoadObject<UStringTable>(nullptr, TEXT("/Game/Data/ST_Texts.ST_Texts"));
	if (!LoadRules(*this, Catalog) || !TestNotNull(TEXT("ST_Texts loads"), Texts))
	{
		return false;
	}
	const auto Has = [Texts](FName Key)
	{
		FString Source;
		return Texts->GetStringTable()->GetSourceString(FTextKey(Key.ToString()), Source) && !Source.IsEmpty();
	};
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	const FZoneMessage Message = DescribeChest(GrantItem(Progress, Catalog, ItemIds::EchoSeal, 1), Progress, Catalog);
	TestTrue(TEXT("The chest has its text"), Has(Message.Key));
	TestTrue(TEXT("And the name"), Has(Message.Name));
	TestTrue(TEXT("The first beacon has its own"), Has(TEXT("World.FirstBeacon")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTalismanDataV2Test, "CenizaYLuz.Data.Talisman.RealVersion2Game", TalismanDataFlags)
bool FTalismanDataV2Test::RunTest(const FString& Parameters)
{
	Ceniza::FGameCatalog Catalog;
	if (!LoadRules(*this, Catalog))
	{
		return false;
	}
	const Ceniza::FSaveParseResult Result = Ceniza::ParseProgress(RealV2, Catalog);
	TestTrue(TEXT("Migrated, not corrupt"), Result.bMigrated && !Result.bWasCorrupt && Result.SourceVersion == 2);
	TestEqual(TEXT("Nothing repaired"), Result.RepairedFields, 0);
	TestTrue(TEXT("Nothing worn"), Result.Progress.Talismans.IsEmpty());
	TestTrue(TEXT("Progress kept"),
		Ceniza::GetSparks(Result.Progress, Catalog) == 167 && Result.Progress.Chests.Num() == 11 && Result.Progress.Gates.Num() == 10);
	const Ceniza::FSaveParseResult Again = Ceniza::ParseProgress(Ceniza::SerializeProgress(Result.Progress, Catalog), Catalog);
	TestTrue(TEXT("Stays"), !Again.bMigrated && Again.RepairedFields == 0 && Again.Progress == Result.Progress);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTalismanDataV1Test, "CenizaYLuz.Data.Talisman.RealVersion1Game", TalismanDataFlags)
bool FTalismanDataV1Test::RunTest(const FString& Parameters)
{
	Ceniza::FGameCatalog Catalog;
	if (!LoadRules(*this, Catalog))
	{
		return false;
	}
	const Ceniza::FSaveParseResult Result = Ceniza::ParseProgress(RealV1, Catalog);
	TestTrue(TEXT("Migrated, not corrupt"), Result.bMigrated && !Result.bWasCorrupt && Result.SourceVersion == 1);
	TestEqual(TEXT("Nothing repaired"), Result.RepairedFields, 0);
	TestTrue(TEXT("Embers worn"), Result.Progress.Talismans == TArray<FName>({Ceniza::ItemIds::Talisman}));
	TestEqual(TEXT("Purchase remembered"), Result.Progress.Purchases.FindRef(TEXT("Oren.Talisman")), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTalismanDataStorageTest, "CenizaYLuz.Data.Talisman.MigratedFileKeepsItsCopy", TalismanDataFlags)
bool FTalismanDataStorageTest::RunTest(const FString& Parameters)
{
	Ceniza::FGameCatalog Catalog;
	if (!LoadRules(*this, Catalog))
	{
		return false;
	}
	// A temporary folder: never the real Saved/SaveGames.
	const FString Dir = FPaths::Combine(FPaths::AutomationTransientDir(), TEXT("CenizaSaveTests"), TEXT("Talismans"));
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	IFileManager::Get().MakeDirectory(*Dir, true);
	const FString Path = FPaths::Combine(Dir, TEXT("Partida.sav"));
	FFileHelper::SaveStringToFile(RealV2, *Path);

	// The log line of the copy that is kept.
	AddExpectedMessagePlain(TEXT("Save file damaged or old"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	const FCenizaSaveLoadResult Result = CenizaSaveStorage::Load(Path, Catalog);
	TestTrue(TEXT("There is a game"), Result.HasGame());
	TestFalse(TEXT("No damage warning"), Result.NeedsWarning());
	FString Backup;
	FFileHelper::LoadFileToString(Backup, *(Path + TEXT(".bak")));
	TestEqual(TEXT("The version 2 file is kept"), Backup, FString(RealV2));
	TestTrue(TEXT("Saved"), CenizaSaveStorage::Save(Path, Result.Parse.Progress, Catalog));
	TestTrue(TEXT("Loads clean"), !CenizaSaveStorage::Load(Path, Catalog).Parse.bMigrated);
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
