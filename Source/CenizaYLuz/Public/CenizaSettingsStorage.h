#pragma once

#include "CoreMinimal.h"

#include "CenizaSettings.h"

/** Result of reading the settings file. */
struct CENIZAYLUZ_API FCenizaSettingsLoadResult
{
	/** Settings to use: always valid (defaults if there was no file or it could not be used). */
	Ceniza::FSettingsParseResult Parse;
	/** The file was on disk. False on a first run. */
	bool bFileExisted = false;
	/** The file was on disk but could not be read (locked, too big, I/O error). Counts as corrupt. */
	bool bReadFailed = false;
	/** A copy of the unusable file was written next to it as `.bak`. */
	bool bBackupWritten = false;
	/** There was no settings file and the complete temporary file of an interrupted write became it. */
	bool bRecovered = false;
};

/** Reads and writes the settings file. Plain functions with the path as a parameter, so tests can use a temporary folder. */
namespace CenizaSettingsStorage
{
	/** `<Saved>/Settings/Settings.txt` */
	CENIZAYLUZ_API FString GetDefaultPath();

	/** Removes the `.bak` and temporary copies beside a settings file (clearing data). True if none is left. */
	CENIZAYLUZ_API bool DeleteCopies(const FString& Path);

	/**
	 * Reads and validates the file. Missing file: a complete temporary file left by an interrupted write is taken as the
	 * settings; else defaults, no error. Corrupt, empty, too big or unreadable file: defaults, and a `.bak` copy of it is
	 * left beside the file. Never throws and never closes the game.
	 */
	CENIZAYLUZ_API FCenizaSettingsLoadResult Load(const FString& Path);

	/**
	 * Writes the settings atomically: a temporary file next to the target, then a rename over it, so a crash or a
	 * full disk never leaves a half-written file. Returns false if it could not be written; the old file stays.
	 */
	CENIZAYLUZ_API bool Save(const FString& Path, const Ceniza::FSettings& Settings);
} // namespace CenizaSettingsStorage
