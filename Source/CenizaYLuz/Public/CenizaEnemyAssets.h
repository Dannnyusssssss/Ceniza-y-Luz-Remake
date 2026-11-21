#pragma once

#include "CoreMinimal.h"

#include "CenizaEnemyAnim.h"

/**
 * Where the enemies' assets live. Each kind has its own skeletal mesh (/Game/Characters/Enemies/<Kind>/SK_<Kind>, slots Body and Glow
 * with the outline as the overlay material) and six clips (.../Anims/A_<Kind>_<Clip>); the Shooter's projectile is a static mesh.
 */
namespace CenizaEnemyAssets
{
	/** Name of the clip in the file: "Idle", "Move", "Windup", "Attack", "Stagger" or "Spawn". */
	CENIZAYLUZ_API const TCHAR* ClipName(Ceniza::EEnemyClip Clip);

	CENIZAYLUZ_API FString MeshPath(FName Kind);
	CENIZAYLUZ_API FString SkeletonPath(FName Kind);
	CENIZAYLUZ_API FString ClipPath(FName Kind, Ceniza::EEnemyClip Clip);

	/** The Shooter's projectile. */
	CENIZAYLUZ_API extern const TCHAR* const ProjectileMeshPath;

	/** The mark over the enemy the target lock holds, and its material. */
	CENIZAYLUZ_API extern const TCHAR* const LockMarkerMeshPath;
	CENIZAYLUZ_API extern const TCHAR* const LockMarkerMaterialPath;

	/** The bone of the Shooter where the projectile comes out. */
	CENIZAYLUZ_API extern const TCHAR* const MuzzleBoneName;

	/** The combat arena map, and the tags of its spawn points (TargetPoint actors tagged EnemySpawn and Spawn<index>). */
	CENIZAYLUZ_API extern const TCHAR* const ArenaMapPath;
	CENIZAYLUZ_API extern const TCHAR* const ArenaMapName;
	CENIZAYLUZ_API extern const TCHAR* const SpawnPointTag;
	CENIZAYLUZ_API extern const TCHAR* const SpawnIndexTagPrefix;

	/** Names of the parameters of the enemy materials. */
	CENIZAYLUZ_API extern const TCHAR* const ParamWindupGlow;
	CENIZAYLUZ_API extern const TCHAR* const ParamDissolve;
	CENIZAYLUZ_API extern const TCHAR* const ParamHitFlash;
} // namespace CenizaEnemyAssets
