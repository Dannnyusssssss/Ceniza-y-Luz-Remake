#pragma once

#include "CoreMinimal.h"

#include "CenizaCatalog.h"
#include "CenizaProgress.h"

namespace Ceniza
{
	/** Everything a player with a given progress can get to. */
	struct CENIZALOGIC_API FReach
	{
		/** Arrival points. */
		TArray<FPlace> Places;
		TArray<FName> Chests;
		TArray<FName> Shrines;
		/** Puzzles with all their pieces in reach (those lit by the Pulse only once it is known). */
		TArray<FName> Puzzles;
		/** Shut key gates that can be walked up to. */
		TArray<FName> KeyGates;
		/** Shut crystal a Dash can break (only once it is known). */
		TArray<FName> Crystals;
		TArray<FName> BossRooms;

		bool CanReach(const FPlace& Place) const { return Places.Contains(Place); }
	};

	/**
	 * Walks the whole adventure from the start of a new game over the ground of the zones: walls, shut gates, cracks and, with
	 * the Dash, the jumps of PlanDash over them. A zone without shape counts as open from side to side. It takes some
	 * milliseconds and allocates: for loading a save and for the data tests, never while playing.
	 */
	CENIZALOGIC_API void FindReach(const FGameCatalog& Catalog, const FProgress& Progress, FReach& Out);

	/**
	 * One round of playing as far as possible: takes the Blade, opens chests, solves puzzles, learns abilities, uses keys, breaks
	 * crystal and beats the bosses that are in reach now. False if nothing was left to do.
	 */
	CENIZALOGIC_API bool AdvancePlaythrough(FProgress& Progress, const FGameCatalog& Catalog);
} // namespace Ceniza
