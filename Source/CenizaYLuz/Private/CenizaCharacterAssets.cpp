#include "CenizaCharacterAssets.h"

#include "CenizaDataRows.h"
#include "Engine/DataTable.h"

namespace CenizaCharacterAssets
{
	const TCHAR* const DefaultCharacterId = TEXT("Alba");
	const TCHAR* const CharactersTablePath = TEXT("/Game/Data/DT_Characters.DT_Characters");

	namespace
	{
		FString MeshAsset(const FString& Folder, const FString& Name)
		{
			return FString::Printf(TEXT("/Game/Characters/Provisional/%s/SkeletalMeshes/%s.%s"), *Folder, *Name, *Name);
		}
	} // namespace

	FCenizaCharacterAssetPaths MakePaths(FName CharacterId)
	{
		const FString Folder = CharacterId.ToString().ToLower();
		FCenizaCharacterAssetPaths Paths;
		Paths.Body = MeshAsset(Folder, Folder);
		Paths.Face = MeshAsset(Folder, Folder + TEXT("Face"));
		Paths.Idle = MeshAsset(Folder, Folder + TEXT("idle"));
		Paths.Walk = MeshAsset(Folder, Folder + TEXT("walk"));
		Paths.Run = MeshAsset(Folder, Folder + TEXT("run"));
		Paths.Dodge = MeshAsset(Folder, Folder + TEXT("dodge"));
		Paths.Attack1 = MeshAsset(Folder, Folder + TEXT("attack1"));
		Paths.Attack2 = MeshAsset(Folder, Folder + TEXT("attack2"));
		Paths.Attack3 = MeshAsset(Folder, Folder + TEXT("attack3"));
		return Paths;
	}

	bool ResolveCharacterId(FName Candidate, FName& OutCanonical)
	{
		if (Candidate.IsNone())
		{
			return false;
		}
		const UDataTable* Table = LoadObject<UDataTable>(nullptr, CharactersTablePath);
		if (!Table || Table->GetRowStruct() != FCenizaCharacterRow::StaticStruct())
		{
			return false;
		}
		for (const FName& Row : Table->GetRowNames())
		{
			// FName compares without regard to case, so "ciro" finds "Ciro".
			if (Row == Candidate)
			{
				OutCanonical = Row;
				return true;
			}
		}
		return false;
	}
} // namespace CenizaCharacterAssets
