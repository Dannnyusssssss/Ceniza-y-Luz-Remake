#pragma once

#include "CoreMinimal.h"

#include "CenizaProgress.h"

namespace Ceniza
{
	/**
	 * Text key of what the player has to do next, so nobody is left not knowing where to go. It follows the order of the
	 * adventure; after the Guardian the way to the Fortress stays sealed for now.
	 */
	CENIZALOGIC_API FName CurrentObjective(const FProgress& Progress);
} // namespace Ceniza
