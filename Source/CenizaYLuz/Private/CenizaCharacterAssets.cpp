#include "CenizaCharacterAssets.h"

#include "CenizaDataRows.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaCharacterAssets, Log, All);

namespace CenizaCharacterAssets
{
	const TCHAR* const DefaultCharacterId = TEXT("Alba");
	const TCHAR* const CharactersTablePath = TEXT("/Game/Data/DT_Characters.DT_Characters");

	const TCHAR* const SkeletonPath = TEXT("/Game/Characters/Shared/SKEL_Twins.SKEL_Twins");
	const TCHAR* const DummyMeshPath = TEXT("/Game/Props/Dummy/SM_Dummy.SM_Dummy");
	const TCHAR* const BladeBoneName = TEXT("weapon_r");
	const TCHAR* const FaceSlotName = TEXT("Face");
	const TCHAR* const BladeSlotName = TEXT("Blade");
	const TCHAR* const HiltSlotName = TEXT("Hilt");

	namespace
	{
		FString AssetPathOf(const FString& Folder, const FString& Name)
		{
			return FString::Printf(TEXT("%s/%s.%s"), *Folder, *Name, *Name);
		}

		/** File name of each clip, in the order of Ceniza::EAnimClip. */
		constexpr const TCHAR* ClipNames[Ceniza::AnimClipCount] = {TEXT("A_Idle"), TEXT("A_Walk"), TEXT("A_Run"), TEXT("A_Dodge"),
			TEXT("A_Attack1"), TEXT("A_Attack2"), TEXT("A_Attack3"), TEXT("A_Hurt"), TEXT("A_Fall"), TEXT("A_Air"), TEXT("A_Pulse")};
	} // namespace

	FCenizaCharacterAssetPaths MakePaths(FName CharacterId)
	{
		const FString Id = CharacterId.ToString();
		FCenizaCharacterAssetPaths Paths;
		Paths.Body = AssetPathOf(FString::Printf(TEXT("/Game/Characters/%s"), *Id), FString::Printf(TEXT("SK_%s"), *Id));
		Paths.Blade = AssetPathOf(TEXT("/Game/Props/Blade"), TEXT("SM_Blade"));
		Paths.BladeMaterial = AssetPathOf(TEXT("/Game/Materials"), FString::Printf(TEXT("MI_%s_Blade"), *Id));
		Paths.HiltMaterial = AssetPathOf(TEXT("/Game/Materials"), FString::Printf(TEXT("MI_%s_Hilt"), *Id));
		return Paths;
	}

	FString ClipPath(Ceniza::EAnimClip Clip)
	{
		const int32 Index = static_cast<int32>(Clip);
		return AssetPathOf(TEXT("/Game/Characters/Shared/Anims"), ClipNames[FMath::Clamp(Index, 0, Ceniza::AnimClipCount - 1)]);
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

	float LoadHeightScale(FName CharacterId)
	{
		const UDataTable* Table = LoadObject<UDataTable>(nullptr, CharactersTablePath);
		if (!Table || Table->GetRowStruct() != FCenizaCharacterRow::StaticStruct())
		{
			return 1.0f;
		}
		const FCenizaCharacterRow* Row = Table->FindRow<FCenizaCharacterRow>(CharacterId, TEXT("HeightScale"), false);
		// A scale outside a sane range would swallow the character or hide it: it counts as no scale.
		return Row && Row->HeightScale >= 0.5f && Row->HeightScale <= 2.0f ? Row->HeightScale : 1.0f;
	}

	bool ApplyBody(USkeletalMeshComponent& Body, FName CharacterId, float& OutScale)
	{
		const FCenizaCharacterAssetPaths Paths = MakePaths(CharacterId);
		USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *Paths.Body);
		if (!Mesh)
		{
			UE_LOG(LogCenizaCharacterAssets, Error, TEXT("Character %s: mesh not found (%s)."), *CharacterId.ToString(), *Paths.Body);
			return false;
		}
		Body.SetSkeletalMesh(Mesh);
		// The twins differ in height: the data scales the mesh around the feet (the capsule is the same).
		OutScale = LoadHeightScale(CharacterId);
		Body.SetRelativeScale3D(FVector(OutScale));
		return true;
	}

	UStaticMesh* ApplyBlade(UStaticMeshComponent& Blade, USkeletalMeshComponent& Body, FName CharacterId)
	{
		const FCenizaCharacterAssetPaths Paths = MakePaths(CharacterId);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Paths.Blade);
		if (!Mesh)
		{
			UE_LOG(LogCenizaCharacterAssets, Warning, TEXT("Character %s: the Blade's mesh was not found (%s)."), *CharacterId.ToString(),
				*Paths.Blade);
			return nullptr;
		}
		Blade.SetStaticMesh(Mesh);
		// The Blade's colours are the character's: their own materials in the two slots.
		UMaterialInterface* const BladeMaterial = LoadObject<UMaterialInterface>(nullptr, *Paths.BladeMaterial);
		UMaterialInterface* const HiltMaterial = LoadObject<UMaterialInterface>(nullptr, *Paths.HiltMaterial);
		if (BladeMaterial)
		{
			Blade.SetMaterialByName(FName(BladeSlotName), BladeMaterial);
		}
		if (HiltMaterial)
		{
			Blade.SetMaterialByName(FName(HiltSlotName), HiltMaterial);
		}
		if (!BladeMaterial || !HiltMaterial)
		{
			UE_LOG(LogCenizaCharacterAssets, Warning, TEXT("Character %s: Blade materials missing (%s, %s)."), *CharacterId.ToString(),
				*Paths.BladeMaterial, *Paths.HiltMaterial);
		}
		// On the socket of the right hand with no offset (the socket's own transform places it), scaled with the mesh.
		Blade.AttachToComponent(&Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, FName(BladeBoneName));
		return Mesh;
	}
} // namespace CenizaCharacterAssets
