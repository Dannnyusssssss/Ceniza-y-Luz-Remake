#include "CenizaProgress.h"
#include "CenizaSaveStorage.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags SaveStorageFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** A clean temporary folder for one test (never the real Saved/SaveGames). */
	struct FTempSaveDir
	{
		explicit FTempSaveDir(const TCHAR* Name) : Dir(FPaths::Combine(FPaths::AutomationTransientDir(), TEXT("CenizaSaveTests"), Name))
		{
			IFileManager::Get().DeleteDirectory(*Dir, false, true);
			IFileManager::Get().MakeDirectory(*Dir, true);
		}

		~FTempSaveDir() { IFileManager::Get().DeleteDirectory(*Dir, false, true); }

		FString FilePath() const { return FPaths::Combine(Dir, TEXT("Partida.sav")); }

		FString Dir;
	};

	/** The least the save rules need. */
	Ceniza::FGameCatalog StorageCatalog()
	{
		Ceniza::FGameCatalog Catalog;
		Catalog.Characters = {TEXT("Alba")};
		Catalog.Items = {{TEXT("Sparks"), Ceniza::EItemType::Currency, 100}};
		Catalog.Zones = {{TEXT("Village"), FName(), {TEXT("Start")}}};
		Catalog.StartZone = TEXT("Village");
		Catalog.StartEntry = TEXT("Start");
		Catalog.Health.StartHearts = 3;
		return Catalog;
	}

	Ceniza::FProgress StorageProgress(const Ceniza::FGameCatalog& Catalog, int32 Sparks)
	{
		Ceniza::FProgress Progress = Ceniza::NewProgress(Catalog, TEXT("Alba"));
		Ceniza::AddSparks(Progress, Catalog, Sparks);
		return Progress;
	}

	bool SaveFileExists(const FString& Path)
	{
		return IFileManager::Get().FileExists(*Path);
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaveStorageMissingTest, "CenizaYLuz.Save.Storage.MissingFile", SaveStorageFlags)
bool FSaveStorageMissingTest::RunTest(const FString& Parameters)
{
	const FTempSaveDir Temp(TEXT("Missing"));
	const Ceniza::FGameCatalog Catalog = StorageCatalog();
	const FCenizaSaveLoadResult Result = CenizaSaveStorage::Load(Temp.FilePath(), Catalog);
	TestFalse(TEXT("No game"), Result.HasGame());
	TestFalse(TEXT("Nothing to warn about"), Result.NeedsWarning());
	TestFalse(TEXT("No backup of nothing"), SaveFileExists(Temp.FilePath() + TEXT(".bak")));
	TestTrue(TEXT("A new game to start from"), Result.Parse.Progress == StorageProgress(Catalog, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaveStorageRoundTripTest, "CenizaYLuz.Save.Storage.SaveAndLoad", SaveStorageFlags)
bool FSaveStorageRoundTripTest::RunTest(const FString& Parameters)
{
	const FTempSaveDir Temp(TEXT("RoundTrip"));
	const Ceniza::FGameCatalog Catalog = StorageCatalog();
	TestTrue(TEXT("Saved"), CenizaSaveStorage::Save(Temp.FilePath(), StorageProgress(Catalog, 10), Catalog));
	TestTrue(TEXT("Saved over"), CenizaSaveStorage::Save(Temp.FilePath(), StorageProgress(Catalog, 42), Catalog));
	TestFalse(TEXT("No temporary file left"), SaveFileExists(Temp.FilePath() + TEXT(".tmp")));
	const FCenizaSaveLoadResult Result = CenizaSaveStorage::Load(Temp.FilePath(), Catalog);
	TestTrue(TEXT("There is a game"), Result.HasGame());
	TestTrue(TEXT("The last one"), Result.Parse.Progress == StorageProgress(Catalog, 42));
	TestFalse(TEXT("No warning"), Result.NeedsWarning());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaveStorageCorruptTest, "CenizaYLuz.Save.Storage.CorruptFileMakesBackup", SaveStorageFlags)
bool FSaveStorageCorruptTest::RunTest(const FString& Parameters)
{
	const FTempSaveDir Temp(TEXT("Corrupt"));
	const Ceniza::FGameCatalog Catalog = StorageCatalog();
	FFileHelper::SaveStringToFile(TEXT("this is not a save"), *Temp.FilePath());
	const FCenizaSaveLoadResult Result = CenizaSaveStorage::Load(Temp.FilePath(), Catalog);
	TestFalse(TEXT("No game"), Result.HasGame());
	TestTrue(TEXT("Warn"), Result.NeedsWarning());
	TestTrue(TEXT("Backup written"), Result.bBackupWritten);
	FString Backup;
	FFileHelper::LoadFileToString(Backup, *(Temp.FilePath() + TEXT(".bak")));
	TestEqual(TEXT("The copy keeps the original"), Backup, FString(TEXT("this is not a save")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaveStorageHugeTest, "CenizaYLuz.Save.Storage.HugeFileIsNotRead", SaveStorageFlags)
bool FSaveStorageHugeTest::RunTest(const FString& Parameters)
{
	const FTempSaveDir Temp(TEXT("Huge"));
	const Ceniza::FGameCatalog Catalog = StorageCatalog();
	FFileHelper::SaveStringToFile(FString::ChrN(Ceniza::SaveMaxRawLength * 4 + 1, TEXT('a')), *Temp.FilePath());
	const FCenizaSaveLoadResult Result = CenizaSaveStorage::Load(Temp.FilePath(), Catalog);
	TestTrue(TEXT("Not read"), Result.bReadFailed);
	TestTrue(TEXT("Corrupt"), Result.Parse.bWasCorrupt);
	TestTrue(TEXT("Kept a copy"), Result.bBackupWritten);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaveStorageRecoverTest, "CenizaYLuz.Save.Storage.InterruptedWriteIsRecovered", SaveStorageFlags)
bool FSaveStorageRecoverTest::RunTest(const FString& Parameters)
{
	const FTempSaveDir Temp(TEXT("Recover"));
	const Ceniza::FGameCatalog Catalog = StorageCatalog();
	FFileHelper::SaveStringToFile(Ceniza::SerializeProgress(StorageProgress(Catalog, 7), Catalog), *(Temp.FilePath() + TEXT(".tmp")));
	const FCenizaSaveLoadResult Result = CenizaSaveStorage::Load(Temp.FilePath(), Catalog);
	TestTrue(TEXT("Recovered"), Result.bRecovered && Result.HasGame());
	TestTrue(TEXT("With its sparks"), Result.Parse.Progress == StorageProgress(Catalog, 7));
	TestTrue(TEXT("Now it is the save"), SaveFileExists(Temp.FilePath()));

	// A half written temporary file is not a game.
	const FTempSaveDir Half(TEXT("RecoverHalf"));
	FFileHelper::SaveStringToFile(TEXT("version=1\ncharacter=Alba\n"), *(Half.FilePath() + TEXT(".tmp")));
	TestFalse(TEXT("Not used"), CenizaSaveStorage::Load(Half.FilePath(), Catalog).HasGame());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaveStorageDeleteTest, "CenizaYLuz.Save.Storage.DeleteRemovesEverything", SaveStorageFlags)
bool FSaveStorageDeleteTest::RunTest(const FString& Parameters)
{
	const FTempSaveDir Temp(TEXT("Delete"));
	const Ceniza::FGameCatalog Catalog = StorageCatalog();
	CenizaSaveStorage::Save(Temp.FilePath(), StorageProgress(Catalog, 1), Catalog);
	FFileHelper::SaveStringToFile(TEXT("old"), *(Temp.FilePath() + TEXT(".bak")));
	FFileHelper::SaveStringToFile(TEXT("old"), *(Temp.FilePath() + TEXT(".tmp")));
	TestTrue(TEXT("Deleted"), CenizaSaveStorage::Delete(Temp.FilePath()));
	TestFalse(TEXT("No game afterwards"), CenizaSaveStorage::Load(Temp.FilePath(), Catalog).HasGame());
	TestTrue(TEXT("Deleting nothing is fine"), CenizaSaveStorage::Delete(Temp.FilePath()));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
