#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	struct FGameCatalog;
	struct FProgress;

	/**
	 * Takes out of a loaded game what cannot be true (an open gate without what opens it, an ability its shrine cannot have
	 * taught, a boss beaten without the Dash) and moves a place that cannot be got to back to a safe one. Ids must already be
	 * checked against the catalog. Returns how many things it changed.
	 */
	int32 RepairProgress(FProgress& Progress, const FGameCatalog& Catalog);
} // namespace Ceniza
