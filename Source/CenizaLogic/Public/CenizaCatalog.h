#pragma once

#include "CoreMinimal.h"

#include "CenizaAbility.h"
#include "CenizaCombatKit.h"
#include "CenizaDialogue.h"
#include "CenizaGuardianParams.h"
#include "CenizaInteract.h"
#include "CenizaItems.h"
#include "CenizaPlayerHealth.h"
#include "CenizaPuzzle.h"
#include "CenizaSparks.h"
#include "CenizaTalisman.h"

namespace Ceniza
{
	/** Numbers of the economy (Data/Balance.csv: Beacon, Potion, Shop, Temple, Heart). */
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
		/** Where it stands in its zone, if bPlaced. */
		FVector2D Position = FVector2D::ZeroVector;
		bool bPlaced = false;
	};

	/** A zone of Data/Zones.json: only what the rules need (the map has the rest). */
	struct FZoneDef
	{
		FName Id;
		FName NameKey;
		/** Arrival points; the first one is where the adventure comes in from the zone before. */
		TArray<FName> Entries;
		/*
		 * The shape of the zone on the ground, for the rules of the abilities. Empty (Bounds not valid) if the data has none.
		 */
		FBox2D Bounds{ForceInit};
		/** Where each arrival point is, in the order of Entries. */
		TArray<FVector2D> EntryPositions;
		/** Solid blocks (the gates are apart). */
		TArray<FBox2D> Walls;
		/** Ground that cannot be walked on: a crack, deep water. */
		TArray<FBox2D> Cracks;
		/** Height of the roof of a closed zone, in cm; 0 under the sky. */
		double CeilingHeight = 0.0;

		bool HasShape() const { return Bounds.bIsValid; }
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
		/** Crystal: broken by the Dash. */
		Shatter,
		/** Opens by itself when the boss is beaten. */
		Boss,
		/** Never opens (for now): examining it tells why. */
		Sealed,
	};

	struct FGateDef
	{
		FName Id;
		FName Zone;
		EGateKind Kind = EGateKind::Flag;
		/** Flag, puzzle, key item or boss; the text key of a sealed way; none for crystal. */
		FName Target;
		/** What it covers on the ground; not valid if unknown. */
		FBox2D Area{ForceInit};
	};

	/** A way out of a zone: where it leads. */
	struct FExitDef
	{
		FName Id;
		FName Zone;
		FName ToZone;
		FName ToEntry;
		/** What it covers on the ground; not valid if unknown. */
		FBox2D Area{ForceInit};
	};

	/** A shrine that teaches an ability. */
	struct FShrineDef
	{
		FName Id;
		FName Zone;
		FName Ability;
		FVector2D Position = FVector2D::ZeroVector;
	};

	/** The room of a boss: it wakes when the player comes in and never leaves it. */
	struct FBossRoomDef
	{
		/** Id of the boss. */
		FName Id;
		FName Zone;
		FVector2D Position = FVector2D::ZeroVector;
		/** Where it looks, in radians. */
		double Yaw = 0.0;
		FBox2D Area{ForceInit};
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
		TArray<FShrineDef> Shrines;
		TArray<FBossRoomDef> BossRooms;
		FPulseParams Pulse;
		FDashParams Dash;
		/** Charges of Light, perfect dodge and counter-attack. */
		FCombatKitParams Kit;
		/** The slots and what the talismans do. */
		FTalismanRules Talismans;
		/** Valid only with bHasGuardian. */
		FGuardianParams Guardian;
		bool bHasGuardian = false;
		/** The barrier of its room and the enemies it calls. */
		FGuardianEncounterParams Encounter;
		FSparkParams Sparks;
		/** Radius of the player's body (Player.Radius), in cm. */
		double PlayerRadius = 40.0;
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
		const FShrineDef* FindShrine(FName Id) const;
		/** The room of a boss, by its id. */
		const FBossRoomDef* FindBossRoom(FName Boss) const;
	};

	/** Cross references and ranges of the whole catalog. True if nothing is wrong; otherwise one message per problem. */
	CENIZALOGIC_API bool ValidateCatalog(const FGameCatalog& Catalog, TArray<FString>& OutErrors);
} // namespace Ceniza
