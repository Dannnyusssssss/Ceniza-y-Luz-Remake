#include "CenizaSettingsStorage.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags StorageTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** A clean temporary folder for one test (inside the transient automation folder, never the real Saved/Settings). */
	struct FTempSettingsDir
	{
		explicit FTempSettingsDir(const TCHAR* Name)
			: Dir(FPaths::Combine(FPaths::AutomationTransientDir(), TEXT("CenizaSettingsTests"), Name))
		{
			IFileManager::Get().DeleteDirectory(*Dir, false, true);
			IFileManager::Get().MakeDirectory(*Dir, true);
		}

		~FTempSettingsDir() { IFileManager::Get().DeleteDirectory(*Dir, false, true); }

		FString FilePath() const { return FPaths::Combine(Dir, TEXT("Settings.txt")); }

		FString Dir;
	};
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsStorageMissingFileTest, "CenizaYLuz.Settings.Storage.MissingFile", StorageTestFlags)
bool FSettingsStorageMissingFileTest::RunTest(const FString& Parameters)
{
	const FTempSettingsDir Temp(TEXT("Missing"));
	const FCenizaSettingsLoadResult Result = CenizaSettingsStorage::Load(Temp.FilePath());
	TestFalse(TEXT("No file on a first run"), Result.bFileExisted);
	TestFalse(TEXT("A missing file is not corruption"), Result.Parse.bWasCorrupt);
	TestTrue(TEXT("Defaults"), Result.Parse.Settings == Ceniza::FSettings());
	TestFalse(TEXT("No backup for nothing"), IFileManager::Get().FileExists(*(Temp.FilePath() + TEXT(".bak"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsStorageRoundTripTest, "CenizaYLuz.Settings.Storage.SaveAndLoad", StorageTestFlags)
bool FSettingsStorageRoundTripTest::RunTest(const FString& Parameters)
{
	const FTempSettingsDir Temp(TEXT("RoundTrip"));
	Ceniza::FSettings Custom;
	Custom.Quality = 3;
	Custom.bReduceFlashing = true;
	Custom.MusicVolume = 0.25f;

	// A folder that does not exist yet is created.
	const FString Nested = FPaths::Combine(Temp.Dir, TEXT("Nested"), TEXT("Settings.txt"));
	TestTrue(TEXT("Save into a new folder"), CenizaSettingsStorage::Save(Nested, Custom));
	TestFalse(TEXT("The temporary file does not stay"), IFileManager::Get().FileExists(*(Nested + TEXT(".tmp"))));

	const FCenizaSettingsLoadResult Result = CenizaSettingsStorage::Load(Nested);
	TestTrue(TEXT("File found"), Result.bFileExisted);
	TestFalse(TEXT("Not corrupt"), Result.Parse.bWasCorrupt);
	TestTrue(TEXT("Same settings back"), Result.Parse.Settings == Custom);

	// Saving over an existing file replaces it completely.
	Custom.Quality = 1;
	TestTrue(TEXT("Save over the old file"), CenizaSettingsStorage::Save(Nested, Custom));
	TestEqual(TEXT("New content"), CenizaSettingsStorage::Load(Nested).Parse.Settings.Quality, 1);
	TestFalse(TEXT("Still no temporary file"), IFileManager::Get().FileExists(*(Nested + TEXT(".tmp"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsStorageCorruptFileTest, "CenizaYLuz.Settings.Storage.CorruptFileMakesBackup", StorageTestFlags)
bool FSettingsStorageCorruptFileTest::RunTest(const FString& Parameters)
{
	const FTempSettingsDir Temp(TEXT("Corrupt"));
	const FString Garbage = TEXT("this is not a settings file\n\x01\x02");
	TestTrue(TEXT("Write the damaged file"), FFileHelper::SaveStringToFile(Garbage, *Temp.FilePath()));

	const FCenizaSettingsLoadResult Result = CenizaSettingsStorage::Load(Temp.FilePath());
	TestTrue(TEXT("Corrupt is reported"), Result.Parse.bWasCorrupt);
	TestTrue(TEXT("Defaults are returned"), Result.Parse.Settings == Ceniza::FSettings());
	TestTrue(TEXT("A backup was written"), Result.bBackupWritten);

	FString Backup;
	TestTrue(TEXT("The backup can be read"), FFileHelper::LoadFileToString(Backup, *(Temp.FilePath() + TEXT(".bak"))));
	TestEqual(TEXT("The backup keeps the damaged content"), Backup, Garbage);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsStorageEmptyAndHugeFileTest, "CenizaYLuz.Settings.Storage.EmptyAndHugeFile", StorageTestFlags)
bool FSettingsStorageEmptyAndHugeFileTest::RunTest(const FString& Parameters)
{
	const FTempSettingsDir Temp(TEXT("EmptyHuge"));

	TestTrue(TEXT("Write an empty file"), FFileHelper::SaveStringToFile(FString(), *Temp.FilePath()));
	FCenizaSettingsLoadResult Result = CenizaSettingsStorage::Load(Temp.FilePath());
	TestTrue(TEXT("Empty file is corrupt"), Result.Parse.bWasCorrupt);
	TestTrue(TEXT("Empty file: defaults"), Result.Parse.Settings == Ceniza::FSettings());

	const FString Huge = TEXT("version=1\n") + FString::ChrN(Ceniza::SettingsMaxRawLength * 8, TEXT('x'));
	TestTrue(TEXT("Write a huge file"), FFileHelper::SaveStringToFile(Huge, *Temp.FilePath()));
	Result = CenizaSettingsStorage::Load(Temp.FilePath());
	TestTrue(TEXT("Huge file is corrupt"), Result.Parse.bWasCorrupt);
	TestTrue(TEXT("Huge file: defaults"), Result.Parse.Settings == Ceniza::FSettings());
	TestTrue(TEXT("Huge file: backup"), Result.bBackupWritten);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSettingsStorageDeleteCopiesTest, "CenizaYLuz.Settings.Storage.ClearingDataRemovesCopies", StorageTestFlags)
bool FSettingsStorageDeleteCopiesTest::RunTest(const FString& Parameters)
{
	const FTempSettingsDir Temp(TEXT("Copies"));
	const FString Backup = Temp.FilePath() + TEXT(".bak");
	const FString Unfinished = Temp.FilePath() + TEXT(".tmp");
	TestTrue(TEXT("A settings file"), CenizaSettingsStorage::Save(Temp.FilePath(), Ceniza::FSettings()));
	FFileHelper::SaveStringToFile(TEXT("old"), *Backup);
	FFileHelper::SaveStringToFile(TEXT("half"), *Unfinished);
	TestTrue(TEXT("Copies removed"), CenizaSettingsStorage::DeleteCopies(Temp.FilePath()));
	TestFalse(TEXT("No backup left"), IFileManager::Get().FileExists(*Backup));
	TestFalse(TEXT("No temporary file left"), IFileManager::Get().FileExists(*Unfinished));
	TestTrue(TEXT("The settings themselves stay"), IFileManager::Get().FileExists(*Temp.FilePath()));
	TestTrue(TEXT("Nothing to remove is fine"), CenizaSettingsStorage::DeleteCopies(Temp.FilePath()));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
