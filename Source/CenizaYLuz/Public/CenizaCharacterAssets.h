#pragma once

#include "CoreMinimal.h"

/**
 * Asset paths of one playable character. The provisional models (from the web version) live in
 * /Game/Characters/Provisional/<id>/SkeletalMeshes/ with the id in lower case: `<id>` (body), `<id>Face`,
 * `<id>idle`, `<id>walk`, `<id>run`, `<id>dodge` and `<id>attack1` to `<id>attack3`. The final models of Hito 2 replace these paths.
 */
struct FCenizaCharacterAssetPaths
{
	FString Body;
	FString Face;
	FString Idle;
	FString Walk;
	FString Run;
	FString Dodge;
	FString Attack1;
	FString Attack2;
	FString Attack3;
};

namespace CenizaCharacterAssets
{
	/** Builds the paths for a character id (the row name in DT_Characters, such as "Alba"). */
	CENIZAYLUZ_API FCenizaCharacterAssetPaths MakePaths(FName CharacterId);

	/** Character used when nothing else is chosen. */
	CENIZAYLUZ_API extern const TCHAR* const DefaultCharacterId;

	/** Where DT_Characters lives. */
	CENIZAYLUZ_API extern const TCHAR* const CharactersTablePath;

	/** True if the id is a row of DT_Characters (it ignores case). OutCanonical gets the row's own spelling. */
	CENIZAYLUZ_API bool ResolveCharacterId(FName Candidate, FName& OutCanonical);
} // namespace CenizaCharacterAssets
