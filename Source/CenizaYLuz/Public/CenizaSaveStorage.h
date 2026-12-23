#pragma once

#include "CoreMinimal.h"

#include "CenizaSave.h"

/** Result of reading the save file. */
struct CENIZAYLUZ_API FCenizaSaveLoadResult
{
	/** Progress to use: always valid (a new game if there was no file or it could not be used). */
	Ceniza::FSaveParseResult Parse;
	/** There was a save on disk. False on a first run. */
	bool bFileExisted = false;
	/** It could not be read (locked, too big, I/O error). Counts as corrupt. */
	bool bReadFailed = false;
	/** A copy of the file was written next to it as `.bak`. */
	bool bBackupWritten = false;
	/** The save was missing but a complete temporary file was left by an interrupted write: it was used. */
	bool bRecovered = false;

	/** There is a game to continue. */
	bool HasGame() const { return bFileExisted && !Parse.bWasCorrupt; }

	/** The player must be told: the game was lost or parts of it were. */
	bool NeedsWarning() const { return bFileExisted && (Parse.bWasCorrupt || Parse.RepairedFields > 0); }
};

/** Reads and writes the single save slot. Plain functions with the path as a parameter, so tests use a temporary folder. */
namespace CenizaSaveStorage
{
	/** `<Saved>/SaveGames/Partida.sav` (in a packaged game, under %LOCALAPPDATA%\CenizaYLuz\Saved). */
	CENIZAYLUZ_API FString GetDefaultPath();

	/**
	 * Reads and checks the save. Missing: a new game, no error. Corrupt or unreadable: a new game, a `.bak` copy
	 * and NeedsWarning. Never throws and never closes the game.
	 */
	CENIZAYLUZ_API FCenizaSaveLoadResult Load(const FString& Path, const Ceniza::FGameCatalog& Catalog);

	/**
	 * Writes the save through a temporary file and a rename, so a crash or a full disk never leaves a half-written
	 * game. False if it could not be written; the old file stays.
	 */
	CENIZAYLUZ_API bool Save(const FString& Path, const Ceniza::FProgress& Progress, const Ceniza::FGameCatalog& Catalog);

	/** Removes the save with its copy and temporary file. True if none is left. */
	CENIZAYLUZ_API bool Delete(const FString& Path);
} // namespace CenizaSaveStorage
