#pragma once

#include "CoreMinimal.h"

#include "CenizaDialogue.h"
#include "CenizaInteract.h"
#include "CenizaItems.h"
#include "CenizaPlayerHealth.h"
#include "CenizaPuzzle.h"
#include "CenizaSparks.h"

namespace Ceniza
{
	/** Numbers of the economy (Data/Balance.csv: Beacon, Potion, Shop, Temple, Talisman, Heart). */
	struct FEconomyRules
	{
		/** Share of the maximum life a beacon restores. */
		double BeaconHealFraction = 1.0;
		int32 PotionHealQuarters = 0;
		/** Price the merchant pays back, as a share of the price he asks. */
		double ShopSellFactor = 0.0;
		/** Damage factor per temple level: index 0 is level 1. */
		TArray<double> TempleDamageFactors;
		/** Sparks given for each temple that no longer fits. */
		int32 TempleOverflowSparks = 0;
		double TalismanDodgeCooldownFactor = 1.0;
		int32 FragmentsPerHeart = 4;
	};

	/** One row of Data/Shop.csv. */
	struct FShopEntry
	{
		FName Id;
		FName Vendor;
		FName Item;
		int32 Price = 0;
		/** For temple rows, the level it leaves the Blade at; 0 for the rest. */
		int32 TempleLevel = 0;
		/** Times it can be bought; -1 without limit. */
		int32 Stock = -1;
		int32 Order = 0;
	};

	/** One row of Data/Chests.csv. */
	struct FChestDef
	{
		FName Id;
		FName Zone;
		FName Item;
		int32 Amount = 0;
	};

	/** A zone of Data/Zones.json: only what the rules need (the map has the rest). */
	struct FZoneDef
	{
		FName Id;
		FName NameKey;
		/** Arrival points. */
		TArray<FName> Entries;
	};

	/** A beacon: resting there makes its arrival point the place to come back to. */
	struct FBeaconDef
	{
		FName Id;
		FName Zone;
		FName Entry;
	};

	enum class EGateKind : uint8
	{
		/** Opens by itself when the story flag is set. */
		Flag,
		/** Opens by itself when the puzzle is solved. */
		Puzzle,
		/** Opened by hand with a key, which is used up. */
		Key,
	};

	struct FGateDef
	{
		FName Id;
		FName Zone;
		EGateKind Kind = EGateKind::Flag;
		/** Flag, puzzle or key item. */
		FName Target;
	};

	/** A way out of a zone: where it leads. */
	struct FExitDef
	{
		FName Id;
		FName Zone;
		FName ToZone;
		FName ToEntry;
	};

	/** A sign that can be read. */
	struct FSignDef
	{
		FName Id;
		FName Zone;
		FName TextKey;
	};

	/** Enemies that live around one point of a zone. */
	struct FEnemyGroupDef
	{
		FName Id;
		FName Zone;
		/** Radius of the ring they stand on, in cm. */
		double Spread = 0.0;
		/** Rows of Data/Enemies.csv, one per enemy. */
		TArray<FName> Kinds;
	};

	/** Story marks of the adventure. */
	namespace StoryFlags
	{
		CENIZALOGIC_API extern const FName BladeTaken;
		CENIZALOGIC_API extern const FName GameCompleted;
	} // namespace StoryFlags

	CENIZALOGIC_API bool IsStoryFlag(FName Flag);

	/** Everything the rules read from Data/. The game layer fills it once from the imported tables. */
	struct CENIZALOGIC_API FGameCatalog
	{
		/** Ids of the playable twins (Data/Characters.csv). */
		TArray<FName> Characters;
		TArray<FItemDef> Items;
		TArray<FShopEntry> Shop;
		TArray<FChestDef> Chests;
		/** Ids of the villagers (Data/Npcs.csv). */
		TArray<FName> Npcs;
		TArray<FDialogueLine> Dialogues;
		TArray<FZoneDef> Zones;
		TArray<FBeaconDef> Beacons;
		TArray<FGateDef> Gates;
		TArray<FPuzzleDef> Puzzles;
		TArray<FExitDef> Exits;
		TArray<FSignDef> Signs;
		TArray<FEnemyGroupDef> EnemyGroups;
		FSparkParams Sparks;
		/** Where a new game begins. */
		FName StartZone;
		FName StartEntry;
		FEconomyRules Economy;
		FInteractRules Interact;
		FHealthParams Health;

		const FItemDef* FindItem(FName Id) const;
		/** The first item of a type (there is one of Currency, Potion, Temple and HeartFragment). */
		const FItemDef* FindItemOfType(EItemType Type) const;
		const FShopEntry* FindShopEntry(FName Id) const;
		const FChestDef* FindChest(FName Id) const;
		const FZoneDef* FindZone(FName Id) const;
		const FBeaconDef* FindBeacon(FName Id) const;
		const FGateDef* FindGate(FName Id) const;
		const FPuzzleDef* FindPuzzle(FName Id) const;
		const FExitDef* FindExit(FName Id) const;
		const FSignDef* FindSign(FName Id) const;
		const FEnemyGroupDef* FindEnemyGroup(FName Id) const;
	};

	/** Cross references and ranges of the whole catalog. True if nothing is wrong; otherwise one message per problem. */
	CENIZALOGIC_API bool ValidateCatalog(const FGameCatalog& Catalog, TArray<FString>& OutErrors);
} // namespace Ceniza
