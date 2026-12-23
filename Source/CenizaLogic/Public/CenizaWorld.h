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

	/** Goes through an exit. False (nothing changes) if the zone has no such arrival point. */
	CENIZALOGIC_API bool EnterZone(FProgress& Progress, const FGameCatalog& Catalog, const FPlace& Place);

	/** Rests at a beacon: heals from CurrentQuarters, remembers it as the place to come back to and asks to save. */
	CENIZALOGIC_API FRestResult RestAtBeacon(FProgress& Progress, const FGameCatalog& Catalog, FName Beacon, int32 CurrentQuarters);

	/** After falling: back to the last beacon (or the start) with full life. Sparks and items are kept. */
	CENIZALOGIC_API FRespawnResult Respawn(FProgress& Progress, const FGameCatalog& Catalog);

	/** How the villagers see the adventure. */
	CENIZALOGIC_API EDialogueState DialogueStateFor(const FProgress& Progress);

	/** What a villager says now to the twin being played. */
	CENIZALOGIC_API void DialogueFor(const FProgress& Progress, const FGameCatalog& Catalog, FName Npc, TArray<FSpokenLine>& Out);
} // namespace Ceniza
