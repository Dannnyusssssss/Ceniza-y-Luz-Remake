#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "CenizaBalance.h"
#include "CenizaCharacterAssets.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "StaticMeshResources.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags CharacterTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** The clips are 30 fps: a frame of margin when a length or a time is compared with the data. */
	constexpr double CharacterClipFrame = 1.0 / 30.0;
	constexpr int32 CharacterBoneCount = 79;
	constexpr int32 CharacterMaxTriangles = 60000;
	/** Alba is modelled lock by lock and petal by petal (docs/ART.md); the engine's LODs take care of the distance. */
	constexpr int32 AlbaMaxTriangles = 160000;
	constexpr int32 CharacterMaxMaterials = 6;
	constexpr int32 DummyMaxTriangles = 5000;
	const TCHAR* const CharacterIds[] = {TEXT("Alba"), TEXT("Ciro")};

	USkeletalMesh* CharacterLoadMesh(const TCHAR* Id)
	{
		return LoadObject<USkeletalMesh>(nullptr, *CenizaCharacterAssets::MakePaths(FName(Id)).Body);
	}

	bool CharacterHasScalar(const UMaterialInterface* Material, const TCHAR* Name)
	{
		if (!Material)
		{
			return false;
		}
		TArray<FMaterialParameterInfo> Infos;
		TArray<FGuid> Ids;
		Material->GetAllScalarParameterInfo(Infos, Ids);
		return Infos.ContainsByPredicate([Name](const FMaterialParameterInfo& Info) { return Info.Name == FName(Name); });
	}

	int32 CharacterTriangleBudget(const TCHAR* Id)
	{
		return FName(Id) == FName(TEXT("Alba")) ? AlbaMaxTriangles : CharacterMaxTriangles;
	}

	UAnimSequence* CharacterLoadClip(Ceniza::EAnimClip Clip)
	{
		return LoadObject<UAnimSequence>(nullptr, *CenizaCharacterAssets::ClipPath(Clip));
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaTwinsSkeletonTest, "CenizaYLuz.Character.Assets.TwinsShareTheSkeleton", CharacterTestFlags)
bool FCenizaTwinsSkeletonTest::RunTest(const FString& Parameters)
{
	const USkeleton* Shared = LoadObject<USkeleton>(nullptr, CenizaCharacterAssets::SkeletonPath);
	if (!TestNotNull(TEXT("SKEL_Twins loads"), Shared))
	{
		return false;
	}
	for (const TCHAR* Id : CharacterIds)
	{
		const USkeletalMesh* Mesh = CharacterLoadMesh(Id);
		if (!TestNotNull(*FString::Printf(TEXT("%s loads"), Id), Mesh))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s uses SKEL_Twins"), Id), Mesh->GetSkeleton() == Shared);
		TestEqual(*FString::Printf(TEXT("%s has the contract's bones"), Id), Mesh->GetRefSkeleton().GetNum(), CharacterBoneCount);
	}
	for (int32 Index = 0; Index < Ceniza::AnimClipCount; ++Index)
	{
		const UAnimSequence* Clip = CharacterLoadClip(static_cast<Ceniza::EAnimClip>(Index));
		if (TestNotNull(*FString::Printf(TEXT("Clip %d exists"), Index), Clip))
		{
			TestTrue(*FString::Printf(TEXT("Clip %d is on SKEL_Twins"), Index), Clip->GetSkeleton() == Shared);
			TestFalse(*FString::Printf(TEXT("Clip %d has no root motion"), Index), Clip->bEnableRootMotion);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaClipTimesTest, "CenizaYLuz.Character.Assets.ClipsMatchBalance", CharacterTestFlags)
bool FCenizaClipTimesTest::RunTest(const FString& Parameters)
{
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, CenizaBalance::BalanceTablePath);
	FCenizaPlayerTuning Tuning;
	if (!TestTrue(TEXT("The balance loads"), CenizaBalance::LoadPlayerTuning(Table, Tuning)))
	{
		return false;
	}
	const UAnimSequence* Dodge = CharacterLoadClip(Ceniza::EAnimClip::Dodge);
	if (TestNotNull(TEXT("A_Dodge"), Dodge))
	{
		TestTrue(TEXT("A_Dodge lasts Dodge.Duration, to within a frame"),
			FMath::Abs(Dodge->GetPlayLength() - Tuning.Player.Dodge.Duration) <= CharacterClipFrame + 1e-4);
	}
	for (int32 Swing = 0; Swing < Ceniza::ComboStepCount; ++Swing)
	{
		const Ceniza::FComboStepParams& Data = Tuning.Player.Combo.Steps[Swing];
		const UAnimSequence* Clip =
			CharacterLoadClip(static_cast<Ceniza::EAnimClip>(static_cast<int32>(Ceniza::EAnimClip::Attack1) + Swing));
		if (!TestNotNull(*FString::Printf(TEXT("A_Attack%d"), Swing + 1), Clip))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("A_Attack%d lasts Combo%d.Duration, to within a frame"), Swing + 1, Swing + 1),
			FMath::Abs(Clip->GetPlayLength() - Data.Duration) <= CharacterClipFrame + 1e-4);

		// ONE notify state with the hit window, where HitFrom and HitTo put the blade's blow.
		int32 Windows = 0;
		for (const FAnimNotifyEvent& Event : Clip->Notifies)
		{
			if (!Event.NotifyStateClass)
			{
				continue;
			}
			++Windows;
			TestTrue(*FString::Printf(TEXT("A_Attack%d: the window starts at HitFrom, to within a frame"), Swing + 1),
				FMath::Abs(Event.GetTriggerTime() - Data.HitFrom) <= CharacterClipFrame + 1e-4);
			TestTrue(*FString::Printf(TEXT("A_Attack%d: the window ends at HitTo, to within a frame"), Swing + 1),
				FMath::Abs(Event.GetTriggerTime() + Event.GetDuration() - Data.HitTo) <= CharacterClipFrame + 1e-4);
		}
		TestEqual(*FString::Printf(TEXT("A_Attack%d has one hit window"), Swing + 1), Windows, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaCharacterBudgetTest, "CenizaYLuz.Character.Assets.BudgetsAndSocket", CharacterTestFlags)
bool FCenizaCharacterBudgetTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Id : CharacterIds)
	{
		const USkeletalMesh* Mesh = CharacterLoadMesh(Id);
		if (!TestNotNull(*FString::Printf(TEXT("%s loads"), Id), Mesh))
		{
			continue;
		}
		const FSkeletalMeshRenderData* Render = Mesh->GetResourceForRendering();
		if (TestTrue(*FString::Printf(TEXT("%s has render data"), Id), Render && Render->LODRenderData.Num() > 0))
		{
			const int32 Triangles = Render->LODRenderData[0].GetTotalFaces();
			AddInfo(FString::Printf(TEXT("%s: LOD0 has %d triangles, %d LODs"), Id, Triangles, Render->LODRenderData.Num()));
			const int32 Budget = CharacterTriangleBudget(Id);
			TestTrue(*FString::Printf(TEXT("%s: LOD0 has at most %d triangles"), Id, Budget), Triangles <= Budget);
		}
		TestTrue(*FString::Printf(TEXT("%s has at most %d materials"), Id, CharacterMaxMaterials),
			Mesh->GetMaterials().Num() <= CharacterMaxMaterials);
		// The Blade attaches to the bone weapon_r of the right hand (the socket of that bone has no offset).
		TestTrue(*FString::Printf(TEXT("%s has the bone weapon_r"), Id),
			Mesh->GetRefSkeleton().FindBoneIndex(FName(CenizaCharacterAssets::BladeBoneName)) != INDEX_NONE);
		int32 SocketsOnTheBone = 0;
		for (const USkeletalMeshSocket* Socket : Mesh->GetMeshOnlySocketList())
		{
			SocketsOnTheBone += Socket && Socket->BoneName == FName(CenizaCharacterAssets::BladeBoneName) ? 1 : 0;
		}
		TestEqual(*FString::Printf(TEXT("%s has one socket on weapon_r"), Id), SocketsOnTheBone, 1);
		if (!Mesh->FindSocket(FName(CenizaCharacterAssets::BladeBoneName)))
		{
			// The imported socket has no name (it saved as None), so it cannot be found by name: the code uses the bone.
			AddWarning(FString::Printf(TEXT("%s: the socket on weapon_r has no name; the game attaches the Blade to the bone."), Id));
		}

		// The feet are on the mesh's origin (the actor puts that origin at the bottom of the capsule).
		const FBoxSphereBounds Bounds = Mesh->GetBounds();
		AddInfo(FString::Printf(TEXT("%s: bounds origin z %.2f, half height %.2f"), Id, Bounds.Origin.Z, Bounds.BoxExtent.Z));
		TestTrue(*FString::Printf(TEXT("%s: the lowest point is on the origin (within 3 cm)"), Id),
			FMath::Abs(Bounds.Origin.Z - Bounds.BoxExtent.Z) <= 3.0);
	}

	const UStaticMesh* Dummy = LoadObject<UStaticMesh>(nullptr, CenizaCharacterAssets::DummyMeshPath);
	if (TestNotNull(TEXT("The dummy loads"), Dummy))
	{
		const FStaticMeshRenderData* Render = Dummy->GetRenderData();
		if (TestTrue(TEXT("The dummy has render data"), Render && Render->LODResources.Num() > 0))
		{
			const int32 Triangles = Render->LODResources[0].GetNumTriangles();
			AddInfo(FString::Printf(TEXT("Dummy: %d triangles"), Triangles));
			TestTrue(TEXT("The dummy has at most 5000 triangles"), Triangles <= DummyMaxTriangles);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCenizaCharacterMaterialsTest, "CenizaYLuz.Character.Assets.MaterialsHaveTheParameters", CharacterTestFlags)
bool FCenizaCharacterMaterialsTest::RunTest(const FString& Parameters)
{
	const FName FaceSlot(CenizaCharacterAssets::FaceSlotName);
	for (const TCHAR* Id : CharacterIds)
	{
		const USkeletalMesh* Mesh = CharacterLoadMesh(Id);
		if (!TestNotNull(*FString::Printf(TEXT("%s loads"), Id), Mesh))
		{
			continue;
		}
		bool bHasFace = false;
		for (const FSkeletalMaterial& Slot : Mesh->GetMaterials())
		{
			TestNotNull(
				*FString::Printf(TEXT("%s: slot %s has a material"), Id, *Slot.MaterialSlotName.ToString()), Slot.MaterialInterface.Get());
			// The hit tint works on every part of the body, and the face reads its expression from the material.
			TestTrue(*FString::Printf(TEXT("%s: slot %s has HitFlash"), Id, *Slot.MaterialSlotName.ToString()),
				CharacterHasScalar(Slot.MaterialInterface, TEXT("HitFlash")));
			if (Slot.MaterialSlotName == FaceSlot)
			{
				bHasFace = true;
				TestTrue(*FString::Printf(TEXT("%s: the face has Expression"), Id),
					CharacterHasScalar(Slot.MaterialInterface, TEXT("Expression")));
			}
		}
		TestTrue(*FString::Printf(TEXT("%s has a Face slot"), Id), bHasFace);

		const FCenizaCharacterAssetPaths Paths = CenizaCharacterAssets::MakePaths(FName(Id));
		for (const FString* Path : {&Paths.BladeMaterial, &Paths.HiltMaterial})
		{
			const UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, **Path);
			TestNotNull(*FString::Printf(TEXT("%s exists"), **Path), Material);
			TestTrue(*FString::Printf(TEXT("%s has HitFlash"), **Path), CharacterHasScalar(Material, TEXT("HitFlash")));
		}
	}

	const UStaticMesh* Blade = LoadObject<UStaticMesh>(nullptr, *CenizaCharacterAssets::MakePaths(FName(TEXT("Alba"))).Blade);
	if (TestNotNull(TEXT("The Blade loads"), Blade))
	{
		TestEqual(TEXT("The Blade has two slots"), Blade->GetStaticMaterials().Num(), 2);
		TestTrue(
			TEXT("Its slots are Blade and Hilt"), Blade->GetMaterialIndex(FName(CenizaCharacterAssets::BladeSlotName)) != INDEX_NONE &&
													  Blade->GetMaterialIndex(FName(CenizaCharacterAssets::HiltSlotName)) != INDEX_NONE);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
