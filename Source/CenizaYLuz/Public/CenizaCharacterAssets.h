#pragma once

#include "CoreMinimal.h"

#include "CenizaAnimSelector.h"

class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Asset paths of the playable characters. Alba and Ciro share one skeleton (SKEL_Twins) and the nine animation clips; each has
 * its own skeletal mesh (/Game/Characters/<Id>/SK_<Id>, with the slots Body, Hair and Face and the socket weapon_r) and its own
 * materials of the Blade of Light (/Game/Materials/MI_<Id>_Blade and MI_<Id>_Hilt) on the shared static mesh of the Blade.
 */
struct FCenizaCharacterAssetPaths
{
	/** Skeletal mesh of the character. */
	FString Body;
	/** Static mesh of the Blade of Light (the same for both). */
	FString Blade;
	/** Materials of the two slots of the Blade, Blade and Hilt, in this character's colours. */
	FString BladeMaterial;
	FString HiltMaterial;
};

namespace CenizaCharacterAssets
{
	/** Builds the paths for a character id (the row name in DT_Characters, such as "Alba"). */
	CENIZAYLUZ_API FCenizaCharacterAssetPaths MakePaths(FName CharacterId);

	/** Path of a shared clip (A_Idle, A_Walk, A_Run, A_Dodge, A_Attack1..3, A_Hurt, A_Fall). */
	CENIZAYLUZ_API FString ClipPath(Ceniza::EAnimClip Clip);

	/** Where the shared skeleton of the twins lives. */
	CENIZAYLUZ_API extern const TCHAR* const SkeletonPath;

	/** Mesh of the practice dummy. */
	CENIZAYLUZ_API extern const TCHAR* const DummyMeshPath;

	/**
	 * The bone of the right hand where the Blade attaches (the socket on it has no offset, so the bone is the same place), and
	 * the names of the slots the code looks for. The imported socket saved with no name, hence the bone.
	 */
	CENIZAYLUZ_API extern const TCHAR* const BladeBoneName;
	CENIZAYLUZ_API extern const TCHAR* const FaceSlotName;
	CENIZAYLUZ_API extern const TCHAR* const BladeSlotName;
	CENIZAYLUZ_API extern const TCHAR* const HiltSlotName;

	/** Character used when nothing else is chosen. */
	CENIZAYLUZ_API extern const TCHAR* const DefaultCharacterId;

	/** Where DT_Characters lives. */
	CENIZAYLUZ_API extern const TCHAR* const CharactersTablePath;

	/** True if the id is a row of DT_Characters (it ignores case). OutCanonical gets the row's own spelling. */
	CENIZAYLUZ_API bool ResolveCharacterId(FName Candidate, FName& OutCanonical);

	/** HeightScale of the character's row in DT_Characters (1 if the row or the table is missing). */
	CENIZAYLUZ_API float LoadHeightScale(FName CharacterId);

	/** Puts the character's mesh on Body, scaled to its height (OutScale). False, with an error logged, if it is missing. */
	CENIZAYLUZ_API bool ApplyBody(USkeletalMeshComponent& Body, FName CharacterId, float& OutScale);

	/**
	 * Puts the Blade, in the character's colours, on Blade and attaches it to Body's right hand. Returns its mesh, or null
	 * (with a warning) if it is missing.
	 */
	CENIZAYLUZ_API UStaticMesh* ApplyBlade(UStaticMeshComponent& Blade, USkeletalMeshComponent& Body, FName CharacterId);
} // namespace CenizaCharacterAssets
