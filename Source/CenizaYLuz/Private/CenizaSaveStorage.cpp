#include "CenizaSaveStorage.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaSave, Log, All);

namespace CenizaSaveStorage
{
	namespace
	{
		const TCHAR* const SaveFolder = TEXT("SaveGames");
		const TCHAR* const SaveFileName = TEXT("Partida.sav");
		const TCHAR* const SaveBackupSuffix = TEXT(".bak");
		const TCHAR* const SaveTempSuffix = TEXT(".tmp");
		/** A character is at most 4 bytes in UTF-8: a bigger file cannot be a save, so it is not even read. */
		constexpr int64 MaxSaveFileBytes = static_cast<int64>(Ceniza::SaveMaxRawLength) * 4;

		/** False if the file is too big or cannot be read. */
		bool ReadSaveText(const FString& Path, FString& Out)
		{
			const int64 Size = IFileManager::Get().FileSize(*Path);
			return Size >= 0 && Size <= MaxSaveFileBytes && FFileHelper::LoadFileToString(Out, *Path);
		}

		/** Takes the temporary file of an interrupted write as the save, only if it is complete and sound. */
		bool RecoverFromTemp(const FString& Path, const Ceniza::FGameCatalog& Catalog)
		{
			const FString TempPath = Path + SaveTempSuffix;
			FString Text;
			if (!IFileManager::Get().FileExists(*TempPath) || !ReadSaveText(TempPath, Text))
			{
				return false;
			}
			const Ceniza::FSaveParseResult Parse = Ceniza::ParseProgress(Text, Catalog);
			return !Parse.bWasCorrupt && IFileManager::Get().Move(*Path, *TempPath, true, true, false, true);
		}
	} // namespace

	FString GetDefaultPath()
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), SaveFolder, SaveFileName);
	}

	FCenizaSaveLoadResult Load(const FString& Path, const Ceniza::FGameCatalog& Catalog)
	{
		FCenizaSaveLoadResult Result;
		IFileManager& FileManager = IFileManager::Get();
		if (!FileManager.FileExists(*Path))
		{
			Result.bRecovered = RecoverFromTemp(Path, Catalog);
			if (!Result.bRecovered)
			{
				// An empty text parses as a new game; there was nothing to lose.
				Result.Parse = Ceniza::ParseProgress(FString(), Catalog);
				Result.Parse.bWasCorrupt = false;
				return Result;
			}
		}
		Result.bFileExisted = true;

		FString Text;
		Result.bReadFailed = !ReadSaveText(Path, Text);
		Result.Parse = Ceniza::ParseProgress(Result.bReadFailed ? FString() : Text, Catalog);
		if (Result.Parse.NeedsBackup())
		{
			const FString BackupPath = Path + SaveBackupSuffix;
			Result.bBackupWritten = FileManager.Copy(*BackupPath, *Path, true) == COPY_OK;
			UE_LOG(LogCenizaSave, Warning, TEXT("Save file damaged or old (corrupt: %d, repaired: %d). Backup written: %d"),
				Result.Parse.bWasCorrupt ? 1 : 0, Result.Parse.RepairedFields, Result.bBackupWritten ? 1 : 0);
		}
		return Result;
	}

	bool Save(const FString& Path, const Ceniza::FProgress& Progress, const Ceniza::FGameCatalog& Catalog)
	{
		IFileManager& FileManager = IFileManager::Get();
		FileManager.MakeDirectory(*FPaths::GetPath(Path), true);

		const FString TempPath = Path + SaveTempSuffix;
		const FString Text = Ceniza::SerializeProgress(Progress, Catalog);
		if (!FFileHelper::SaveStringToFile(Text, *TempPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			UE_LOG(LogCenizaSave, Warning, TEXT("Could not write the temporary save file."));
			FileManager.Delete(*TempPath, false, true, true);
			return false;
		}
		if (!FileManager.Move(*Path, *TempPath, true, true, false, true))
		{
			UE_LOG(LogCenizaSave, Warning, TEXT("Could not replace the save file."));
			return false;
		}
		return true;
	}

	bool Delete(const FString& Path)
	{
		IFileManager& FileManager = IFileManager::Get();
		bool bGone = true;
		for (const FString& File : {Path, Path + SaveBackupSuffix, Path + SaveTempSuffix})
		{
			FileManager.Delete(*File, false, true, true);
			bGone = !FileManager.FileExists(*File) && bGone;
		}
		return bGone;
	}
} // namespace CenizaSaveStorage
