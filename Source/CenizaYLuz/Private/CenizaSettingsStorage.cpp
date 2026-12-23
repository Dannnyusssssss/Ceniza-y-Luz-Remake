#include "CenizaSettingsStorage.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaSettingsStorage, Log, All);

namespace CenizaSettingsStorage
{
	namespace
	{
		const TCHAR* const SettingsFolder = TEXT("Settings");
		const TCHAR* const SettingsFileName = TEXT("Settings.txt");
		const TCHAR* const BackupSuffix = TEXT(".bak");
		const TCHAR* const TempSuffix = TEXT(".tmp");
		/** A character is at most 4 bytes in UTF-8: a bigger file cannot be valid settings, so it is not even read. */
		constexpr int64 MaxFileBytes = static_cast<int64>(Ceniza::SettingsMaxRawLength) * 4;

		void BackUpUnusableFile(const FString& Path, FCenizaSettingsLoadResult& Result)
		{
			const FString BackupPath = Path + BackupSuffix;
			Result.bBackupWritten = IFileManager::Get().Copy(*BackupPath, *Path, true) == COPY_OK;
			UE_LOG(LogCenizaSettingsStorage, Warning, TEXT("Settings file is unusable; defaults used. Backup written: %s"),
				Result.bBackupWritten ? TEXT("yes") : TEXT("no"));
		}
	} // namespace

	FString GetDefaultPath()
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), SettingsFolder, SettingsFileName);
	}

	bool DeleteCopies(const FString& Path)
	{
		IFileManager& FileManager = IFileManager::Get();
		bool bNoneLeft = true;
		for (const TCHAR* Suffix : {BackupSuffix, TempSuffix})
		{
			const FString Copy = Path + Suffix;
			if (FileManager.FileExists(*Copy))
			{
				bNoneLeft &= FileManager.Delete(*Copy, false, true, true);
			}
		}
		return bNoneLeft;
	}

	FCenizaSettingsLoadResult Load(const FString& Path)
	{
		FCenizaSettingsLoadResult Result;
		IFileManager& FileManager = IFileManager::Get();
		if (!FileManager.FileExists(*Path))
		{
			return Result;
		}
		Result.bFileExisted = true;

		FString Text;
		const int64 Size = FileManager.FileSize(*Path);
		const bool bReadable = Size >= 0 && Size <= MaxFileBytes && FFileHelper::LoadFileToString(Text, *Path);
		if (!bReadable)
		{
			// Too big or unreadable: report it as corrupt with defaults (an empty text parses that way).
			Result.bReadFailed = Size >= 0 && Size <= MaxFileBytes;
			Result.Parse = Ceniza::ParseSettings(FString());
		}
		else
		{
			Result.Parse = Ceniza::ParseSettings(Text);
		}

		if (Result.Parse.bWasCorrupt)
		{
			BackUpUnusableFile(Path, Result);
		}
		return Result;
	}

	bool Save(const FString& Path, const Ceniza::FSettings& Settings)
	{
		IFileManager& FileManager = IFileManager::Get();
		FileManager.MakeDirectory(*FPaths::GetPath(Path), true);

		const FString TempPath = Path + TempSuffix;
		const FString Text = Ceniza::SerializeSettings(Settings);
		if (!FFileHelper::SaveStringToFile(Text, *TempPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			UE_LOG(LogCenizaSettingsStorage, Warning, TEXT("Could not write the temporary settings file."));
			FileManager.Delete(*TempPath, false, true, true);
			return false;
		}

		// Rename over the old file: the target is either the old or the new content, never a mix.
		if (!FileManager.Move(*Path, *TempPath, true, true, false, true))
		{
			UE_LOG(LogCenizaSettingsStorage, Warning, TEXT("Could not replace the settings file."));
			FileManager.Delete(*TempPath, false, true, true);
			return false;
		}
		return true;
	}
} // namespace CenizaSettingsStorage
