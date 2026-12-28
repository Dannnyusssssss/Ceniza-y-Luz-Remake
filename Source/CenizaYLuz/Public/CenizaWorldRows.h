#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"

#include "CenizaWorldRows.generated.h"

/*
 * Row structs of the world DataTables. Items, shop, chests, villagers and dialogues come from their CSV in Data/; zones,
 * beacons, gates and puzzles are the part of Zones.json and Puzzles.json that the rules need (the importer flattens it;
 * the positions stay in the JSON for the map). Lists inside a cell are "A;B;C" and cells of a grid "col:row;col:row".
 */

/** One item (Data/Items.csv). */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaItemRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Currency, Potion, Temple, HeartFragment, Key or Special. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Type;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName NameKey;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName DescriptionKey;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MaxCount = 0;

	/** The merchant buys it back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool Sellable = false;
};

/** One thing a merchant sells (Data/Shop.csv). */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaShopRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Vendor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Item;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Price = 0;

	/** Level the Blade is left at (temple rows); 0 for the rest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 TempleLevel = 0;

	/** -1 without limit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Stock = -1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Order = 0;
};

/** What a chest holds (Data/Chests.csv). The row name is the chest id of Zones.json. */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaChestRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Zone;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Item;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Amount = 0;
};

/** A villager (Data/Npcs.csv). Colors are "#RRGGBB" text. */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaNpcRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName NameKey;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName RoleKey;

	/** Name of its model: Ilse, Teo, Mara or Oren. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Model;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float HeightScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString SkinColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString HairColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString EyesColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString IrisColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString OutfitColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString OutfitDarkColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString AccentColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString PantsColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString BootsColor;
};

/** One line of a conversation (Data/Dialogues.csv). */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaDialogueRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Npc;

	/** Before, After or Finished. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName State;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Line = 0;

	/** The villager or "Player". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Speaker;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName TextKeyAlba;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName TextKeyCiro;
};

/** A zone (Data/Zones.json). */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaZoneRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName NameKey;

	/** Arrival points, "A;B;C". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Entries;

	/** Arrival point of a new game: set only in the start zone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName StartEntry;
};

/** A beacon (Data/Zones.json). */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaBeaconRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Zone;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Entry;
};

/** A gate (Data/Zones.json). */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaGateRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Zone;

	/** flag, puzzle, key, shatter, boss or sealed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Kind;

	/** The flag, puzzle, key item or boss; the text of a sealed one; nothing for crystal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Target;
};

/** A puzzle (Data/Puzzles.json). */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaPuzzleRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Zone;

	/** blocks or sequence. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Kind;

	/** Sign with the clue. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName HintSign;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float OriginX = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float OriginY = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float CellSize = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Cols = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Rows = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Solids;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Blocks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Plates;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Switches;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Order;

	/** Symbol of each switch, in the order of Switches. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Symbols;
};

/** A way out of a zone (Data/Zones.json). */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaExitRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Zone;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName ToZone;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName ToEntry;
};

/** A sign (Data/Zones.json). */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaSignRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Zone;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName TextKey;
};

/** Enemies around one point of a zone (Data/Zones.json). */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaEnemyGroupRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Zone;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Spread = 0.0f;

	/** Rows of DT_Enemies, "A;B;C". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Kinds;
};
