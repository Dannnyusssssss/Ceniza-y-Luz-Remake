#include "CenizaSettingsSubsystem.h"

#include "CenizaSettingsStorage.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaSettings, Log, All);

void UCenizaSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FilePath = CenizaSettingsStorage::GetDefaultPath();
	Reload();
}

void UCenizaSettingsSubsystem::Reload()
{
	const FCenizaSettingsLoadResult Loaded = CenizaSettingsStorage::Load(FilePath);
	Settings = Loaded.Parse.Settings;
	bFileWasCorrupt = Loaded.Parse.bWasCorrupt;

	if (Loaded.Parse.bWasCorrupt || Loaded.Parse.bMigrated)
	{
		// Leave a clean file behind: the damaged one is already saved as `.bak`, and an old one is now current.
		SaveNow();
	}
	UE_LOG(LogCenizaSettings, Log, TEXT("Settings loaded (file existed: %s, corrupt: %s, migrated: %s)."),
		Loaded.bFileExisted ? TEXT("yes") : TEXT("no"), Loaded.Parse.bWasCorrupt ? TEXT("yes") : TEXT("no"),
		Loaded.Parse.bMigrated ? TEXT("yes") : TEXT("no"));
}

bool UCenizaSettingsSubsystem::SetSettings(const Ceniza::FSettings& NewSettings)
{
	Settings = Ceniza::SanitizeSettings(NewSettings);
	const bool bSaved = SaveNow();
	OnSettingsChanged.Broadcast(Settings);
	return bSaved;
}

bool UCenizaSettingsSubsystem::ResetToDefaults()
{
	return SetSettings(Ceniza::FSettings());
}

void UCenizaSettingsSubsystem::SetFilePath(const FString& NewPath)
{
	FilePath = NewPath;
}

bool UCenizaSettingsSubsystem::SaveNow()
{
	bLastSaveFailed = !CenizaSettingsStorage::Save(FilePath, Settings);
	return !bLastSaveFailed;
}
