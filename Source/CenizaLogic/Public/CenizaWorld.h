#pragma once

#include "CoreMinimal.h"

#include "CenizaProgress.h"

namespace Ceniza
{
	enum class EGateUse : uint8
	{
		/** Opened now with its key. */
		Opened,
		AlreadyOpen,
		/** Missing key, or it opens on its own (flag, puzzle). */
		Locked,
		Unknown,
	};

	struct FRestResult
	{
		bool bRested = false;
		/** Quarters recovered. */
		int32 Healed = 0;
		/** The game must be saved now. */
		bool bSave = false;
		/** The enemies of the zone go back to their places. */
		bool bResetEnemies = false;
		/** No beacon had been rested at before: the player is told what beacons do. */
		bool bFirstBeacon = false;
	};

	struct FRespawnResult
	{
		FPlace Place;
		bool bResetEnemies = false;
	};

	CENIZALOGIC_API bool IsGateRequirementMet(const FProgress& Progress, const FGateDef& Gate);

	/** Opens the flag and puzzle gates whose condition is met. Appends the ones that opened now. */
	CENIZALOGIC_API void RefreshGates(FProgress& Progress, const FGameCatalog& Catalog, TArray<FName>& OutOpened);

	/** The player uses a gate: a key gate opens if the key is carried, and uses it up. */
	CENIZALOGIC_API EGateUse UseGate(FProgress& Progress, const FGameCatalog& Catalog, FName Gate);

	/** Sets a story mark and opens what depends on it. False if it was set already or is unknown. */
	CENIZALOGIC_API bool SetStoryFlag(FProgress& Progress, const FGameCatalog& Catalog, FName Flag, TArray<FName>& OutOpened);

	/** Marks a puzzle solved and opens its gates. False if it was solved already or is unknown. */
	CENIZALOGIC_API bool SolvePuzzle(FProgress& Progress, const FGameCatalog& Catalog, FName Puzzle, TArray<FName>& OutOpened);

	/** Learns an ability at a shrine. False if it is known already or there is no such ability. */
	CENIZALOGIC_API bool LearnAbility(FProgress& Progress, const FGameCatalog& Catalog, FName Ability, TArray<FName>& OutOpened);

	/** Notes the crystal barriers a Dash broke (ids that are not crystal, or already broken, are ignored). */
	CENIZALOGIC_API void ShatterGates(
		FProgress& Progress, const FGameCatalog& Catalog, TConstArrayView<FName> Broken, TArray<FName>& OutOpened);

	/** Notes a beaten boss and opens what it guarded. False if it was noted already or is unknown. */
	CENIZALOGIC_API bool DefeatBoss(FProgress& Progress, const FGameCatalog& Catalog, FName Boss, TArray<FName>& OutOpened);

	/**
	 * True if a body of this radius standing at Position touches the area of an exit. The walls that close a zone may keep its
	 * centre out of the area: touching it is enough.
	 */
	CENIZALOGIC_API bool TouchesExit(const FBox2D& Area, const FVector2D& Position, double BodyRadius);

	/** Goes through an exit. False (nothing changes) if the zone has no such arrival point. */
	CENIZALOGIC_API bool EnterZone(FProgress& Progress, const FGameCatalog& Catalog, const FPlace& Place);

	/** Goes through an exit only if the level of that zone can be opened (bHasMap). Nothing changes otherwise. */
	CENIZALOGIC_API bool TravelTo(FProgress& Progress, const FGameCatalog& Catalog, const FPlace& Place, bool bHasMap);

	/**
	 * For a saved game whose zone has no level: moves it to the beacon, or to the start, whose zone has one. False if nothing
	 * changed.
	 */
	CENIZALOGIC_API bool LeaveMissingZone(FProgress& Progress, const FGameCatalog& Catalog, TFunctionRef<bool(FName)> HasMap);

	/** Rests at a beacon: heals from CurrentQuarters, remembers it as the place to come back to and asks to save. */
	CENIZALOGIC_API FRestResult RestAtBeacon(FProgress& Progress, const FGameCatalog& Catalog, FName Beacon, int32 CurrentQuarters);

	/**
	 * After falling: back to the last beacon; before the first one, to the arrival point the current zone was come into by (or
	 * the start if that is not a real one). Full life; sparks and items are kept.
	 */
	CENIZALOGIC_API FRespawnResult Respawn(FProgress& Progress, const FGameCatalog& Catalog);

	/** How the villagers see the adventure. */
	CENIZALOGIC_API EDialogueState DialogueStateFor(const FProgress& Progress);

	/** What a villager says now to the twin being played. */
	CENIZALOGIC_API void DialogueFor(const FProgress& Progress, const FGameCatalog& Catalog, FName Npc, TArray<FSpokenLine>& Out);
} // namespace Ceniza
