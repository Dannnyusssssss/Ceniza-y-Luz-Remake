#pragma once

#include "CoreMinimal.h"

#include "CenizaCatalog.h"

class UDataTable;

/** The imported tables the catalog is built from. */
struct CENIZAYLUZ_API FCenizaWorldTables
{
	const UDataTable* Balance = nullptr;
	const UDataTable* Characters = nullptr;
	const UDataTable* Items = nullptr;
	const UDataTable* Shop = nullptr;
	const UDataTable* Chests = nullptr;
	const UDataTable* Npcs = nullptr;
	const UDataTable* Dialogues = nullptr;
	const UDataTable* Zones = nullptr;
	const UDataTable* Beacons = nullptr;
	const UDataTable* Gates = nullptr;
	const UDataTable* Puzzles = nullptr;
	const UDataTable* Exits = nullptr;
	const UDataTable* Signs = nullptr;
	const UDataTable* EnemyGroups = nullptr;
	/** Optional: the data may have no ground, altars nor boss yet. */
	const UDataTable* ZoneShapes = nullptr;
	const UDataTable* Shrines = nullptr;
	const UDataTable* BossRooms = nullptr;
	const UDataTable* Guardian = nullptr;
};

namespace CenizaWorldData
{
	/** Loads the tables from /Game/Data (synchronously). False if any that is not optional is missing. */
	CENIZAYLUZ_API bool LoadTables(FCenizaWorldTables& Out, TArray<FString>* OutErrors = nullptr);

	/**
	 * Fills the catalog of the rules and checks it (ValidateCatalog). Anything wrong is an error in the log (and in
	 * OutErrors) and returns false; rows that cannot be read are left out.
	 */
	CENIZAYLUZ_API bool BuildCatalog(const FCenizaWorldTables& Tables, Ceniza::FGameCatalog& Out, TArray<FString>* OutErrors = nullptr);

	/** LoadTables and BuildCatalog. Call once when the game starts, not every frame. */
	CENIZAYLUZ_API bool LoadCatalog(Ceniza::FGameCatalog& Out, TArray<FString>* OutErrors = nullptr);

	/** "col:row;col:row" to cells. False if the text is not that. An empty text is an empty list. */
	CENIZAYLUZ_API bool ParseCells(const FString& Text, TArray<FIntPoint>& Out);

	/** Names of the DT_Balance rows of the economy, the interaction, the sparks and the abilities (for the data tests). */
	CENIZAYLUZ_API void GetRequiredRows(TArray<FName>& Out);
} // namespace CenizaWorldData
