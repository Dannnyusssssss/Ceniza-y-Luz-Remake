#pragma once

#include "CoreMinimal.h"

#include "CenizaGuardianView.h"

/** Where the Guardian's assets live (Content/Python/import_guardian.py and the builders of its materials and effects). */
namespace CenizaGuardianAssets
{
	CENIZAYLUZ_API extern const TCHAR* const BodyMeshPath;
	CENIZAYLUZ_API extern const TCHAR* const ArmorMeshPath;
	CENIZAYLUZ_API extern const TCHAR* const SpikeMeshPath;
	CENIZAYLUZ_API extern const TCHAR* const ShardMeshPath;

	/** Materials of the warnings on the ground (decals). */
	CENIZAYLUZ_API extern const TCHAR* const SweepMarkPath;
	CENIZAYLUZ_API extern const TCHAR* const SpikeMarkPath;
	CENIZAYLUZ_API extern const TCHAR* const ShardsMarkPath;

	/** The armour coming apart, and its still version ("Reduce motion" or "Reduce flashing"). */
	CENIZAYLUZ_API extern const TCHAR* const ArmorBreakPath;
	CENIZAYLUZ_API extern const TCHAR* const ReducedArmorBreakPath;

	/** A_Guardian_<name> of a clip. */
	CENIZAYLUZ_API FString ClipPath(Ceniza::EGuardianClip Clip);
} // namespace CenizaGuardianAssets
