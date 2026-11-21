#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include "CenizaSettings.h"

#include "CenizaSettingsSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FOnCenizaSettingsChanged, const Ceniza::FSettings&);

/**
 * Owns the player settings for the whole session: loads them on start, validates and saves changes.
 * It does not apply them to the engine yet (graphics, audio, input): other systems read the getters
 * and listen to OnSettingsChanged. A damaged file never closes the game: defaults are used and the
 * state is exposed so the UI can tell the player.
 */
UCLASS()
class CENIZAYLUZ_API UCenizaSettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	const Ceniza::FSettings& GetSettings() const { return Settings; }

	bool IsReduceFlashing() const { return Settings.bReduceFlashing; }

	bool IsReduceMotion() const { return Settings.bReduceMotion; }

	/** True if the settings file was damaged or unreadable at start (defaults are in use; a `.bak` copy was attempted). */
	bool WasSettingsFileCorrupt() const { return bFileWasCorrupt; }

	/** True if the last attempt to write the file failed (disk full, no permission). The in-memory settings still apply. */
	bool DidLastSaveFail() const { return bLastSaveFailed; }

	/** Validates (clamps) and stores the settings, saves them and notifies listeners. Returns false if the save failed. */
	bool SetSettings(const Ceniza::FSettings& NewSettings);

	/** Back to the defaults, saved. Returns false if the save failed. */
	bool ResetToDefaults();

	/** Where the settings file lives (overridable for tests). */
	void SetFilePath(const FString& NewPath);
	const FString& GetFilePath() const { return FilePath; }

	/** Reads the file again, replacing the in-memory settings. */
	void Reload();

	FOnCenizaSettingsChanged OnSettingsChanged;

private:
	bool SaveNow();

	Ceniza::FSettings Settings;
	FString FilePath;
	bool bFileWasCorrupt = false;
	bool bLastSaveFailed = false;
};
