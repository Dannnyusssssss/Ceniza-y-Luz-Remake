#pragma once

#include "CoreMinimal.h"

#include "CenizaDataRows.h"
#include "CenizaEnemyParams.h"
#include "CenizaTargetLock.h"
#include "CenizaWaves.h"

class UDataTable;

/** One kind of enemy as the game layer needs it: the logic numbers plus what is only drawn. */
struct CENIZAYLUZ_API FCenizaEnemyDef
{
	Ceniza::FEnemyParams Params;
	/** String Table key of the display name. */
	FName NameKey;
	/** Colours of the model (the materials already carry them; kept for the debug panel and tests). */
	FLinearColor BodyColor = FLinearColor::Black;
	FLinearColor AccentColor = FLinearColor::Black;
	FLinearColor GlowColor = FLinearColor::Black;
};

/** Everything the arena reads from the data: the kinds, the waves and the rules. */
struct CENIZAYLUZ_API FCenizaArenaData
{
	TArray<FCenizaEnemyDef> Enemies;
	TArray<Ceniza::FWaveGroup> Waves;
	Ceniza::FEnemyRules Rules;
	Ceniza::FArenaRules Arena;
	Ceniza::FLockParams Lock;

	const FCenizaEnemyDef* FindEnemy(FName Kind) const;
};

namespace CenizaEnemyData
{
	CENIZAYLUZ_API extern const TCHAR* const EnemiesTablePath;
	CENIZAYLUZ_API extern const TCHAR* const WavesTablePath;

	/**
	 * Reads the rules of DT_Balance group Enemy and the tactics of groups Tactics, Coloso, Acechador and Tirador. Every row is checked (it
	 * must exist, be a number and lie between its Min and Max) and then the whole set is checked by the logic; anything wrong is logged as
	 * an error and the safe default of that number stays. Returns true only if everything was in order. Errors, if asked for, are also
	 * appended to OutErrors.
	 */
	CENIZAYLUZ_API bool LoadEnemyRules(const UDataTable* Balance, Ceniza::FEnemyRules& Out, TArray<FString>* OutErrors = nullptr);

	/** Group Arena. Unusable numbers stay at their defaults (no wait, no loop factor, no minimum distance). */
	CENIZAYLUZ_API bool LoadArenaRules(const UDataTable* Balance, Ceniza::FArenaRules& Out, TArray<FString>* OutErrors = nullptr);

	/** Group LockOn. Unusable numbers leave the lock off (range 0). */
	CENIZAYLUZ_API bool LoadLockParams(const UDataTable* Balance, Ceniza::FLockParams& Out, TArray<FString>* OutErrors = nullptr);

	/** Dummy.StartDistance, in cm. False (and an error in the log) if it is missing or out of its range. */
	CENIZAYLUZ_API bool LoadDummyStartDistance(const UDataTable* Balance, double& Out);

	/** Names of the Balance rows the three loaders above read (for the data tests). */
	CENIZAYLUZ_API void GetRequiredRows(TArray<FName>& Out);

	/** "#RRGGBB" to a linear colour. False if the text is not that. */
	CENIZAYLUZ_API bool ParseHexColor(const FString& Text, FLinearColor& Out);

	/** Checks one row of DT_Enemies and converts it. False with the reason in OutError if anything is wrong. */
	CENIZAYLUZ_API bool ConvertEnemyRow(FName RowName, const FCenizaEnemyRow& Row, FCenizaEnemyDef& Out, FString& OutError);

	/** Converts every valid row of DT_Enemies (an invalid one is left out and reported). Returns how many were kept. */
	CENIZAYLUZ_API int32 LoadEnemies(const UDataTable* Table, TArray<FCenizaEnemyDef>& Out, TArray<FString>* OutErrors = nullptr);

	/** Converts the rows of DT_Waves whose Kind is one of Enemies and whose numbers make sense. Returns how many were kept. */
	CENIZAYLUZ_API int32 LoadWaves(const UDataTable* Table, TConstArrayView<FCenizaEnemyDef> Enemies, TArray<Ceniza::FWaveGroup>& Out,
		TArray<FString>* OutErrors = nullptr);

	/** Loads the three tables from their assets and fills Out. Every problem is logged as an error; returns false if any was found. */
	CENIZAYLUZ_API bool LoadAll(FCenizaArenaData& Out);
} // namespace CenizaEnemyData
