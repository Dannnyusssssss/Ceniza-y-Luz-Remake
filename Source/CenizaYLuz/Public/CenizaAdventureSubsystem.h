#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include "CenizaCatalog.h"
#include "CenizaProgress.h"
#include "CenizaSaveStorage.h"

#include "CenizaAdventureSubsystem.generated.h"

/**
 * The adventure in progress, kept in the game instance across levels: the data of the rules, what the player has
 * (Ceniza::FProgress) and the save file.
 *
 * A session started with -Character= (development builds) is kept in memory only, so it never overwrites the player's
 * game; -SaveSlot=Name (development builds) uses SaveGames/Name.sav and saves there.
 */
UCLASS()
class CENIZAYLUZ_API UCenizaAdventureSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** The data of the rules; null if the imported tables could not be read (reported once). */
	const Ceniza::FGameCatalog* GetCatalog();

	/** True once a game was started or continued. */
	bool IsActive() const { return bActive; }

	Ceniza::FProgress& GetProgress() { return Progress; }

	const Ceniza::FProgress& GetProgress() const { return Progress; }

	/** What is on disk now (for the start screen). A damaged file gets its `.bak` copy. */
	FCenizaSaveLoadResult ReadSave();

	/** A new game for the chosen twin, saved at once. False without data. */
	bool StartNewGame(FName Character);

	/** Takes up the saved game. False if there is none that can be used. */
	bool ContinueGame();

	/** For a map opened directly (development): the saved game if there is one, a new one otherwise. */
	bool EnsureGame(FName Character);

	/** Writes the game. False if it could not be written (the old file stays). True without doing anything if not saving. */
	bool SaveGame();

	/** Removes the saved game with its copies and forgets the game in memory. */
	bool DeleteGame();

	const FString& GetSavePath() const { return SavePath; }

	/** A message for the next screen or level (saved, the warning of a repaired file). */
	void SetPendingNotice(FName TextKey) { PendingNotice = TextKey; }

	FName TakePendingNotice();

	/** The level of a zone: /Game/Maps/L_<Zone>. */
	static FString MapPathForZone(FName Zone);

	/** The zone a map is, or NAME_None (look test, arena). */
	FName ZoneOfWorld(const UWorld& World);

private:
	void UseCharacterOfProgress();

	Ceniza::FGameCatalog Catalog;
	Ceniza::FProgress Progress;
	FString SavePath;
	FName PendingNotice;
	bool bCatalogTried = false;
	bool bCatalogRead = false;
	bool bActive = false;
	bool bSaveAllowed = true;
};
