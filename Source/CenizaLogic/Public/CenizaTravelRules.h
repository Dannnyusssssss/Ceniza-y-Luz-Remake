#pragma once

#include "CoreMinimal.h"

#include "CenizaCatalog.h"
#include "CenizaProgress.h"

/* What a journey needs to know of the world: where the exits lead the character, which are open and where a failure returns. */
namespace Ceniza
{
	/** How close an exit says where it leads, in cm. */
	inline constexpr double ExitHintRange = 400.0;

	/** A closed gate this close to an exit (centre to centre, cm) shuts it. */
	inline constexpr double ExitGateReach = 300.0;

	/** Unit direction on the ground straight out of the zone through this exit. Zero if the shapes are not known. */
	CENIZALOGIC_API FVector2D ExitHeading(const FBox2D& ZoneBounds, const FBox2D& ExitArea);

	/**
	 * How far a straight walk may go: it is tried every Step and ends at the last place that was safe. Never more than Wanted,
	 * zero if the first step is not safe.
	 */
	CENIZALOGIC_API double SafeWalkDistance(double Wanted, double Step, TFunctionRef<bool(double)> IsSafe);

	/** True if no closed gate stands at the exit. */
	CENIZALOGIC_API bool IsExitOpen(const FProgress& Progress, const FGameCatalog& Catalog, const FExitDef& Exit);

	/** The open exit of the zone within Range of the position, or null. */
	CENIZALOGIC_API const FExitDef* FindExitNear(
		const FProgress& Progress, const FGameCatalog& Catalog, FName Zone, const FVector2D& Position, double Range);

	/** The arrival point of the zone nearest to a position: where a failed journey puts the player back. */
	CENIZALOGIC_API bool NearestArrival(const FGameCatalog& Catalog, FName Zone, const FVector2D& Position, FPlace& Out);
} // namespace Ceniza
