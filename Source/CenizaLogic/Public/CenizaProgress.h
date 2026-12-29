#pragma once

#include "CoreMinimal.h"

#include "CenizaCatalog.h"

namespace Ceniza
{
	/** A zone and one of its arrival points. */
	struct FPlace
	{
		FName Zone;
		FName Entry;

		bool operator==(const FPlace& Other) const { return Zone == Other.Zone && Entry == Other.Entry; }
	};

	/** Everything the player keeps during the adventure: this is what is saved. */
	struct CENIZALOGIC_API FProgress
	{
		FName Character;
		/** Where the game goes on when loaded. */
		FPlace Place;
		/** Last beacon rested at (NAME_None before the first one). */
		FName Beacon;
		/** Life in quarters of heart. */
		int32 Quarters = 0;
		/** Sparks, potions, temple level, heart fragments, keys and talismans. */
		FInventory Inventory;
		/** The talismans worn, in slot order: owned, none repeated, never more than the slots (CenizaTalisman.h). */
		TArray<FName> Talismans;
		TArray<FName> Chests;
		TArray<FName> Puzzles;
		TArray<FName> Gates;
		TArray<FName> Flags;
		/** Abilities learnt (AbilityIds). */
		TArray<FName> Abilities;
		/** Bosses beaten (BossIds). */
		TArray<FName> Bosses;
		/** Times each limited shop row was bought. */
		TMap<FName, int32> Purchases;

		bool HasFlag(FName Flag) const { return Flags.Contains(Flag); }

		bool IsChestOpen(FName Chest) const { return Chests.Contains(Chest); }

		bool IsPuzzleSolved(FName Puzzle) const { return Puzzles.Contains(Puzzle); }

		/** A gate opened, or a crystal barrier broken. */
		bool IsGateOpen(FName Gate) const { return Gates.Contains(Gate); }

		bool HasAbility(FName Ability) const { return Abilities.Contains(Ability); }

		bool IsBossDefeated(FName Boss) const { return Bosses.Contains(Boss); }

		bool IsTalismanEquipped(FName Item) const { return Talismans.Contains(Item); }

		bool operator==(const FProgress& Other) const;
	};

	/** A new game: start place, full life, temple 1 and nothing else. */
	CENIZALOGIC_API FProgress NewProgress(const FGameCatalog& Catalog, FName Character);

	CENIZALOGIC_API int32 GetSparks(const FProgress& Progress, const FGameCatalog& Catalog);

	/** Adds (or, negative, takes) sparks within [0, MaxCount]. Returns the change that was made. */
	CENIZALOGIC_API int32 AddSparks(FProgress& Progress, const FGameCatalog& Catalog, int32 Amount);

	/** Level of the Blade, from 1. */
	CENIZALOGIC_API int32 TempleLevel(const FProgress& Progress, const FGameCatalog& Catalog);

	/** Damage multiplier of the Blade at its temple level. */
	CENIZALOGIC_API double TempleDamageFactor(const FProgress& Progress, const FGameCatalog& Catalog);

	/** Hearts the player has: the starting ones plus one for each set of fragments, up to the limit. */
	CENIZALOGIC_API int32 MaxHearts(const FProgress& Progress, const FGameCatalog& Catalog);

	CENIZALOGIC_API int32 MaxQuarters(const FProgress& Progress, const FGameCatalog& Catalog);

	/** Fraction of the wait between rolls with what the player wears. */
	CENIZALOGIC_API double DodgeCooldownFactor(const FProgress& Progress, const FGameCatalog& Catalog);

	/** Sets the running health from the progress (on loading, resting, coming back or gaining a heart). */
	CENIZALOGIC_API void RestoreHealth(const FProgress& Progress, const FGameCatalog& Catalog, FPlayerHealth& Health);

	/** Copies the running health into the progress (before saving or resting). Never below one quarter. */
	CENIZALOGIC_API void SyncHealth(FProgress& Progress, const FPlayerHealth& Health);
} // namespace Ceniza
