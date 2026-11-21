#pragma once

#include "CoreMinimal.h"

#include "CenizaSettingsText.h"

namespace Ceniza
{
	/**
	 * Upgrades the entries of a settings text by one version: FromVersion -> FromVersion + 1. Rewrites old keys into
	 * the new ones (the new key wins if both exist) and counts old values that cannot be carried over as invalid.
	 * Add one case per format change; each step needs its own test.
	 */
	void MigrateSettingsValues(int32 FromVersion, FValueMap& Values, int32& Invalid);
} // namespace Ceniza
