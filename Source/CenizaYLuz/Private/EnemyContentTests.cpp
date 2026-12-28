#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "CenizaBalance.h"
#include "CenizaDataRows.h"
#include "CenizaEnemyAssets.h"
#include "CenizaEnemyData.h"
#include "Engine/DataTable.h"
#include "Engine/Level.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "NavMesh/RecastNavMesh.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags EnemyContentFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** The clips are 30 fps: a frame of margin when a time is compared with the data. */
	constexpr double EnemyClipFrame = 1.0 / 30.0;
	constexpr double EnemyClipTolerance = EnemyClipFrame + 1e-4;
	constexpr int32 ArenaSpawnPointCount = 10;
	const TCHAR* const EnemyKinds[] = {TEXT("Brumilla"), TEXT("Acechador"), TEXT("Coloso"), TEXT("Tirador")};

	bool EnemyHasScalar(const UMaterialInterface* Material, const TCHAR* Name)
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

	/** When a notify of the clip whose track or class is called Name fires, in seconds; a negative number if there is none. */
	double NotifyTime(const UAnimSequence& Clip, const TCHAR* Name)
	{
		for (const FAnimNotifyEvent& Event : Clip.Notifies)
		{
			const bool bByName = Event.NotifyName.ToString().Contains(Name);
			const bool bByClass = (Event.Notify && Event.Notify->GetClass()->GetName().Contains(Name)) ||
								  (Event.NotifyStateClass && Event.NotifyStateClass->GetClass()->GetName().Contains(Name));
			if (bByName || bByClass)
			{
				return Event.GetTriggerTime();
			}
		}
		return -1.0;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyAssetsTest, "CenizaYLuz.Enemies.Assets.MeshSkeletonClipsMaterials", EnemyContentFlags)
bool FEnemyAssetsTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* KindName : EnemyKinds)
	{
		const FName Kind(KindName);
		const USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *CenizaEnemyAssets::MeshPath(Kind));
		const USkeleton* Skeleton = LoadObject<USkeleton>(nullptr, *CenizaEnemyAssets::SkeletonPath(Kind));
		if (!TestNotNull(FString::Printf(TEXT("SK_%s loads"), KindName), Mesh) ||
			!TestNotNull(FString::Printf(TEXT("SKEL_%s loads"), KindName), Skeleton))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s uses its skeleton"), KindName), Mesh->GetSkeleton() == Skeleton);

		for (int32 Index = 0; Index < Ceniza::EnemyClipCount; ++Index)
		{
			const Ceniza::EEnemyClip Clip = static_cast<Ceniza::EEnemyClip>(Index);
			const UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, *CenizaEnemyAssets::ClipPath(Kind, Clip));
			if (TestNotNull(FString::Printf(TEXT("%s: clip %s loads"), KindName, CenizaEnemyAssets::ClipName(Clip)), Sequence))
			{
				TestTrue(FString::Printf(TEXT("%s: clip %s is on its skeleton"), KindName, CenizaEnemyAssets::ClipName(Clip)),
					Sequence->GetSkeleton() == Skeleton);
				TestFalse(FString::Printf(TEXT("%s: clip %s has no root motion"), KindName, CenizaEnemyAssets::ClipName(Clip)),
					Sequence->bEnableRootMotion);
			}
		}

		// Two slots (Body and Glow), each with a material that has the three parameters the code drives.
		TestEqual(FString::Printf(TEXT("%s: two material slots"), KindName), Mesh->GetMaterials().Num(), 2);
		for (const FSkeletalMaterial& Slot : Mesh->GetMaterials())
		{
			const FString SlotName = Slot.MaterialSlotName.ToString();
			if (TestNotNull(FString::Printf(TEXT("%s: slot %s has a material"), KindName, *SlotName), Slot.MaterialInterface.Get()))
			{
				for (const TCHAR* Parameter :
					{CenizaEnemyAssets::ParamWindupGlow, CenizaEnemyAssets::ParamDissolve, CenizaEnemyAssets::ParamHitFlash})
				{
					TestTrue(FString::Printf(TEXT("%s: slot %s has %s"), KindName, *SlotName, Parameter),
						EnemyHasScalar(Slot.MaterialInterface.Get(), Parameter));
				}
			}
		}
		const UMaterialInterface* Overlay = Mesh->GetOverlayMaterial();
		if (TestNotNull(FString::Printf(TEXT("%s: the outline is the overlay material"), KindName), Overlay))
		{
			TestTrue(FString::Printf(TEXT("%s: the outline dissolves too"), KindName),
				EnemyHasScalar(Overlay, CenizaEnemyAssets::ParamDissolve));
		}
	}

	// The Shooter fires from the bone muzzle and its projectile exists.
	const USkeletalMesh* Shooter = LoadObject<USkeletalMesh>(nullptr, *CenizaEnemyAssets::MeshPath(TEXT("Tirador")));
	if (TestNotNull(TEXT("SK_Tirador loads"), Shooter))
	{
		TestTrue(TEXT("The Shooter has the bone muzzle"),
			Shooter->GetRefSkeleton().FindBoneIndex(CenizaEnemyAssets::MuzzleBoneName) != INDEX_NONE);
	}
	TestNotNull(TEXT("SM_TiradorProjectile loads"), LoadObject<UStaticMesh>(nullptr, CenizaEnemyAssets::ProjectileMeshPath));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyClipTimingTest, "CenizaYLuz.Enemies.Assets.ClipsMatchData", EnemyContentFlags)
bool FEnemyClipTimingTest::RunTest(const FString& Parameters)
{
	const UDataTable* Enemies = LoadObject<UDataTable>(nullptr, CenizaEnemyData::EnemiesTablePath);
	const UDataTable* Balance = LoadObject<UDataTable>(nullptr, CenizaBalance::BalanceTablePath);
	if (!TestNotNull(TEXT("DT_Enemies loads"), Enemies) || !TestNotNull(TEXT("DT_Balance loads"), Balance))
	{
		return false;
	}
	Ceniza::FEnemyRules Rules;
	CenizaEnemyData::LoadEnemyRules(Balance, Rules);

	for (const TCHAR* KindName : EnemyKinds)
	{
		const FName Kind(KindName);
		const FCenizaEnemyRow* Row = Enemies->FindRow<FCenizaEnemyRow>(Kind, TEXT("EnemyContent"));
		const UAnimSequence* Attack = LoadObject<UAnimSequence>(nullptr, *CenizaEnemyAssets::ClipPath(Kind, Ceniza::EEnemyClip::Attack));
		const UAnimSequence* Windup = LoadObject<UAnimSequence>(nullptr, *CenizaEnemyAssets::ClipPath(Kind, Ceniza::EEnemyClip::Windup));
		const UAnimSequence* Stagger = LoadObject<UAnimSequence>(nullptr, *CenizaEnemyAssets::ClipPath(Kind, Ceniza::EEnemyClip::Stagger));
		const UAnimSequence* Spawn = LoadObject<UAnimSequence>(nullptr, *CenizaEnemyAssets::ClipPath(Kind, Ceniza::EEnemyClip::Spawn));
		if (!Row || !Attack || !Windup || !Stagger || !Spawn)
		{
			AddError(FString::Printf(TEXT("%s: row or clips missing"), KindName));
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s: the warning clip lasts Windup"), KindName),
			FMath::Abs(Windup->GetPlayLength() - Row->Windup) <= EnemyClipTolerance);
		TestTrue(FString::Printf(TEXT("%s: the attack clip lasts Active + Recover"), KindName),
			FMath::Abs(Attack->GetPlayLength() - (Row->Active + Row->Recover)) <= EnemyClipTolerance);
		TestTrue(FString::Printf(TEXT("%s: the interrupted clip lasts Enemy.Stagger"), KindName),
			FMath::Abs(Stagger->GetPlayLength() - Rules.Stagger) <= EnemyClipTolerance);
		TestTrue(FString::Printf(TEXT("%s: the rising clip lasts Enemy.SpawnTime"), KindName),
			FMath::Abs(Spawn->GetPlayLength() - Rules.SpawnTime) <= EnemyClipTolerance);

		// The clip starts with Active: Impact where the blow can first hurt (ImpactDelay) and ActiveEnd where Active ends.
		const double Impact = NotifyTime(*Attack, TEXT("Impact"));
		const double ActiveEnd = NotifyTime(*Attack, TEXT("ActiveEnd"));
		TestTrue(FString::Printf(TEXT("%s: the attack has an Impact notify"), KindName), Impact >= 0.0);
		TestTrue(FString::Printf(TEXT("%s: the attack has an ActiveEnd notify"), KindName), ActiveEnd >= 0.0);
		TestTrue(FString::Printf(TEXT("%s: Impact comes ImpactDelay into the attack, to within a frame"), KindName),
			FMath::Abs(Impact - Row->ImpactDelay) <= EnemyClipTolerance);
		TestTrue(FString::Printf(TEXT("%s: ActiveEnd comes Active seconds into the attack, to within a frame"), KindName),
			FMath::Abs(ActiveEnd - Row->Active) <= EnemyClipTolerance);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaMapTest, "CenizaYLuz.Enemies.Map.ArenaPointsAndNavigation", EnemyContentFlags)
bool FArenaMapTest::RunTest(const FString& Parameters)
{
	const UWorld* World =
		LoadObject<UWorld>(nullptr, *FString::Printf(TEXT("%s.%s"), CenizaEnemyAssets::ArenaMapPath, CenizaEnemyAssets::ArenaMapName));
	if (!TestNotNull(TEXT("L_Arena loads"), World) || !TestNotNull(TEXT("It has a level"), World->PersistentLevel.Get()))
	{
		return false;
	}
	int32 Starts = 0;
	TSet<int32> SpawnIndices;
	TArray<float> NavRadii;
	for (const AActor* Actor : World->PersistentLevel->Actors)
	{
		if (!Actor)
		{
			continue;
		}
		if (Actor->IsA<APlayerStart>())
		{
			++Starts;
		}
		if (Actor->IsA<ATargetPoint>() && Actor->ActorHasTag(CenizaEnemyAssets::SpawnPointTag))
		{
			for (int32 Index = 0; Index < ArenaSpawnPointCount; ++Index)
			{
				if (Actor->ActorHasTag(*FString::Printf(TEXT("%s%d"), CenizaEnemyAssets::SpawnIndexTagPrefix, Index)))
				{
					SpawnIndices.Add(Index);
				}
			}
		}
		if (const ARecastNavMesh* NavMesh = Cast<ARecastNavMesh>(Actor))
		{
			NavRadii.Add(NavMesh->GetConfig().AgentRadius);
		}
	}
	TestTrue(TEXT("At least one PlayerStart"), Starts >= 1);
	TestEqual(TEXT("Ten different spawn points (Spawn0..Spawn9)"), SpawnIndices.Num(), ArenaSpawnPointCount);

	// One NavMesh for the small enemies and one for the Colossus.
	NavRadii.Sort();
	if (TestEqual(TEXT("Two NavMeshes in the map"), NavRadii.Num(), 2))
	{
		TestTrue(TEXT("The small one fits the Acechador (radius 50)"), NavRadii[0] >= 50.0f && NavRadii[0] < 70.0f);
		TestTrue(TEXT("The large one fits the Coloso (radius 95)"), NavRadii[1] >= 95.0f && NavRadii[1] < 130.0f);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
