#pragma once

#include "CoreMinimal.h"

#include "Engine/DataTable.h"

struct FCenizaWorldTables;

namespace Ceniza
{
	struct FCombatKitParams;
	struct FGameCatalog;
	struct FGuardianEncounterParams;
	struct FTalismanRules;
} // namespace Ceniza

/** Shared by the files that read the world tables into the catalog. */
namespace CenizaWorldData
{
	/** An error in the log and in OutErrors. */
	void ReportWorldError(const FString& Message, TArray<FString>* OutErrors);

	/** "A;B;C" to names. */
	TArray<FName> ParseIds(const FString& Text);

	/** Reads the optional tables (ground, altars, boss rooms and the Guardian). Call after the other tables. */
	void ReadZoneTables(const FCenizaWorldTables& Tables, Ceniza::FGameCatalog& Out, TArray<FString>* OutErrors);

	/** The combat kit (CenizaWorldDataKit.cpp): Read gives a checked balance value, or the fallback; and its rows. */
	void ReadKitRules(Ceniza::FCombatKitParams& Out, TFunctionRef<double(const TCHAR*, double)> Read);
	void GetKitRows(TArray<FName>& Out);

	/** The barrier of the boss and the enemies it calls (CenizaWorldDataKit.cpp), the same way. */
	void ReadEncounterRules(Ceniza::FGuardianEncounterParams& Out, TFunctionRef<double(const TCHAR*, double)> Read);
	void GetEncounterRows(TArray<FName>& Out);

	/** The talismans (CenizaWorldDataKit.cpp), the same way. */
	void ReadTalismanRules(Ceniza::FTalismanRules& Out, TFunctionRef<double(const TCHAR*, double)> Read);
	void GetTalismanRows(TArray<FName>& Out);

	/** Calls Convert for every row; a row it refuses is reported. */
	template<typename TRow, typename TConvert>
	void ForEachWorldRow(const UDataTable& Table, TArray<FString>* OutErrors, TConvert Convert)
	{
		if (Table.GetRowStruct() != TRow::StaticStruct())
		{
			ReportWorldError(FString::Printf(TEXT("%s has the wrong row struct."), *Table.GetName()), OutErrors);
			return;
		}
		for (const TPair<FName, uint8*>& Pair : Table.GetRowMap())
		{
			if (!Convert(Pair.Key, *reinterpret_cast<const TRow*>(Pair.Value)))
			{
				ReportWorldError(FString::Printf(TEXT("%s: row %s cannot be read."), *Table.GetName(), *Pair.Key.ToString()), OutErrors);
			}
		}
	}
} // namespace CenizaWorldData
