#pragma once

#include "CoreMinimal.h"

#include "CenizaCatalog.h"
#include "CenizaCrackGuard.h"
#include "CenizaDash.h"
#include "CenizaProgress.h"

namespace Ceniza
{
	/**
	 * What stands in a zone with what the player has opened, ready for the abilities and the cracks. Build it on entering the
	 * zone and again whenever a gate opens or crystal breaks, not every step.
	 */
	struct CENIZALOGIC_API FZoneObstacles
	{
		/** Walls and shut gates, crystal apart. */
		TArray<FBox2D> Solids;
		/** Crystal still standing. */
		TArray<FDashBarrier> Barriers;
		/** Solids and crystal together: for the Pulse, walking and the cracks. */
		TArray<FBox2D> AllSolids;
		TArray<FBox2D> Cracks;
		FBox2D Bounds{ForceInit};
		double PlayerRadius = 0.0;

		/** For PlanDash; set SweepLimit and Circles if the engine knows of more. It points into these arrays. */
		FDashWorld DashWorld() const;

		/** For FCrackGuard and walking. It points into these arrays. */
		FCrackWorld CrackWorld() const;
	};

	/** Fills Out for a zone (empty if the zone is unknown or has no shape). */
	CENIZALOGIC_API void BuildObstacles(const FGameCatalog& Catalog, FName Zone, const FProgress& Progress, FZoneObstacles& Out);
} // namespace Ceniza
