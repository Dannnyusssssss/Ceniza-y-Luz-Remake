#include "CenizaEnemyAssets.h"

namespace CenizaEnemyAssets
{
	const TCHAR* const ProjectileMeshPath = TEXT("/Game/Characters/Enemies/Tirador/SM_TiradorProjectile.SM_TiradorProjectile");
	const TCHAR* const LockMarkerMeshPath = TEXT("/Game/Props/LockOn/SM_LockOnMarker.SM_LockOnMarker");
	const TCHAR* const LockMarkerMaterialPath = TEXT("/Game/Materials/MI_LockOn.MI_LockOn");
	const TCHAR* const MuzzleBoneName = TEXT("muzzle");
	const TCHAR* const ArenaMapPath = TEXT("/Game/Maps/L_Arena");
	const TCHAR* const ArenaMapName = TEXT("L_Arena");
	const TCHAR* const SpawnPointTag = TEXT("EnemySpawn");
	const TCHAR* const SpawnIndexTagPrefix = TEXT("Spawn");
	const TCHAR* const ParamWindupGlow = TEXT("WindupGlow");
	const TCHAR* const ParamDissolve = TEXT("Dissolve");
	const TCHAR* const ParamHitFlash = TEXT("HitFlash");

	namespace
	{
		FString AssetPath(const FString& Folder, const FString& Name)
		{
			return FString::Printf(TEXT("%s/%s.%s"), *Folder, *Name, *Name);
		}

		FString KindFolder(FName Kind)
		{
			return FString::Printf(TEXT("/Game/Characters/Enemies/%s"), *Kind.ToString());
		}
	} // namespace

	const TCHAR* ClipName(Ceniza::EEnemyClip Clip)
	{
		switch (Clip)
		{
			case Ceniza::EEnemyClip::Idle:
				return TEXT("Idle");
			case Ceniza::EEnemyClip::Move:
				return TEXT("Move");
			case Ceniza::EEnemyClip::Windup:
				return TEXT("Windup");
			case Ceniza::EEnemyClip::Attack:
				return TEXT("Attack");
			case Ceniza::EEnemyClip::Stagger:
				return TEXT("Stagger");
			case Ceniza::EEnemyClip::Spawn:
				return TEXT("Spawn");
		}
		return TEXT("Idle");
	}

	FString MeshPath(FName Kind)
	{
		return AssetPath(KindFolder(Kind), FString::Printf(TEXT("SK_%s"), *Kind.ToString()));
	}

	FString SkeletonPath(FName Kind)
	{
		return AssetPath(KindFolder(Kind), FString::Printf(TEXT("SKEL_%s"), *Kind.ToString()));
	}

	FString ClipPath(FName Kind, Ceniza::EEnemyClip Clip)
	{
		return AssetPath(KindFolder(Kind) + TEXT("/Anims"), FString::Printf(TEXT("A_%s_%s"), *Kind.ToString(), ClipName(Clip)));
	}
} // namespace CenizaEnemyAssets
