#pragma once

#include "CoreMinimal.h"

#include "CenizaSave.h"

/*
 * The rules of the title menu: what "Continue" says about the saved game, when its date can be shown, the drift of the menu
 * camera and the frame limit while a menu is up. The game layer reads the files and draws; nothing here touches them.
 */
namespace Ceniza
{
	/** The menu camera swings this far to each side of its mark (one degree from end to end) once every period. */
	inline constexpr double MenuDriftDegrees = 0.5;
	inline constexpr double MenuDriftPeriodSeconds = 40.0;

	/** Frames per second while a menu is up. */
	inline constexpr int32 MenuFrameRate = 60;

	/** A saved file dated before this year, or later than a day from now, carries an impossible date. */
	inline constexpr int32 OldestSaveYear = 2020;
	inline constexpr int32 SaveDateSlackDays = 1;

	enum class ESaveState : uint8
	{
		/** There is no saved game. */
		None,
		/** There is one, and "Continue" loads what the summary says. */
		Ready,
		/** There is a file that cannot be read. It is never deleted by the menu. */
		Unreadable,
	};

	struct FSaveSummary
	{
		ESaveState State = ESaveState::None;
		FName Character;
		/** Zone the game goes on in. */
		FName Zone;
		int32 Hearts = 0;
		int32 Sparks = 0;
	};

	/**
	 * What "Continue" would load from a parsed save: bFileExisted says whether there was a file at all. A saved zone with no
	 * level (HasMap) is left as loading the game leaves it, so the summary never names a place the game does not go to.
	 */
	CENIZALOGIC_API FSaveSummary SummarizeSave(
		bool bFileExisted, const FSaveParseResult& Parse, const FGameCatalog& Catalog, TFunctionRef<bool(FName)> HasMap);

	enum class ESaveDay : uint8
	{
		/** The date makes no sense: it is not shown. */
		Hidden,
		Today,
		Yesterday,
		Other,
	};

	struct FSaveDate
	{
		ESaveDay Day = ESaveDay::Hidden;
		int32 Year = 0;
		int32 Month = 0;
		int32 DayOfMonth = 0;
		int32 Hour = 0;
		int32 Minute = 0;
		/** Saved in the year of Now: the year need not be said. */
		bool bThisYear = false;
	};

	/** How the date of the saved file (local time) reads at Now (local time). */
	CENIZALOGIC_API FSaveDate DescribeSaveDate(const FDateTime& Saved, const FDateTime& Now);

	/** The camera's turn, in degrees, after Seconds of drifting. It starts centred and stays within MenuDriftDegrees. */
	CENIZALOGIC_API double GetMenuDrift(double Seconds);

	/** The frame limit while a menu is up, given the player's own limit (0: none). Never above the player's. */
	CENIZALOGIC_API int32 GetMenuFrameLimit(int32 PlayerLimit);
} // namespace Ceniza
