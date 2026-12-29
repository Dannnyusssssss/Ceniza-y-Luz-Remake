#pragma once

#include "CoreMinimal.h"

#include "CenizaProgress.h"

namespace Ceniza
{
	/** Current version of the save format. Changing the format means raising this and adding a migration step. */
	inline constexpr int32 SaveVersion = 3;

	/** Largest save text accepted, in characters. Anything longer is treated as corrupt. */
	inline constexpr int32 SaveMaxRawLength = 65536;

	/** `key -> value` pairs of a save text. */
	using FSaveValues = TMap<FString, FString>;

	/** Upgrades the values of version From to From + 1. */
	struct FSaveMigrationStep
	{
		int32 From = 0;
		void (*Apply)(FSaveValues& Values) = nullptr;
	};

	/** Longest list of worn talismans read, in characters; a longer one is dropped without being split. */
	inline constexpr int32 SaveMaxTalismanListLength = 128;

	/** The migrations of the game: from 1, without abilities nor bosses; from 2, without worn talismans. */
	CENIZALOGIC_API TConstArrayView<FSaveMigrationStep> GetSaveMigrations();

	struct FSaveParseResult
	{
		/** Always usable: a new game of the first character if the text could not be trusted. */
		FProgress Progress;
		/** Nothing could be recovered: there is no saved game and the player must be told. */
		bool bWasCorrupt = false;
		bool bMigrated = false;
		int32 SourceVersion = INDEX_NONE;
		/** Fields that were missing or wrong and took a safe value. */
		int32 RepairedFields = 0;

		/** Keep a copy of the original file before it is written over. */
		bool NeedsBackup() const { return bWasCorrupt || bMigrated || RepairedFields > 0; }
	};

	/** The progress as text, without personal data. The same progress always gives the same text. */
	CENIZALOGIC_API FString SerializeProgress(const FProgress& Progress, const FGameCatalog& Catalog);

	/**
	 * Reads a save and checks it field by field against the catalog. Unreadable, truncated, from a newer game or
	 * without a known character: corrupt. A single bad field takes a safe value and is counted.
	 */
	CENIZALOGIC_API FSaveParseResult ParseProgress(
		const FString& Text, const FGameCatalog& Catalog, TConstArrayView<FSaveMigrationStep> Migrations = GetSaveMigrations());
} // namespace Ceniza
