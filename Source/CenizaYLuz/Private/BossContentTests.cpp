#include "Animation/AnimSequence.h"
#include "CenizaBalance.h"
#include "CenizaCatalog.h"
#include "CenizaEnemyData.h"
#include "CenizaGuardianEncounter.h"
#include "CenizaWorldData.h"
#include "CenizaContrast.h"
#include "CenizaGuardianAssets.h"
#include "CenizaDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "NiagaraSystem.h"
#include "UI/CenizaHudParts.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	constexpr EAutomationTestFlags BossTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaBossContrastTest, "CenizaYLuz.Boss.Hud.OutlineContrastAndHeight", BossTestFlags)
bool FCenizaBossContrastTest::RunTest(const FString& Parameters)
{
	// Nothing stands behind the HUD: words and bars are read against the solid ring around them.
	using namespace CenizaUi;
	for (const ETextSize Size : {ETextSize::Normal, ETextSize::Large, ETextSize::ExtraLarge})
	{
		for (const ETextStyle Style : {ETextStyle::Body, ETextStyle::Data, ETextStyle::Label})
		{
			const FSlateFontInfo Font = OutlinedFont(Style, Size);
			const FLinearColor Ring = Font.OutlineSettings.OutlineColor;
			TestTrue(TEXT("The ring is solid"), Ring.A >= 1.0f);
			TestTrue(TEXT("The ring is at least 2 px"), Font.OutlineSettings.OutlineSize >= 2);
			TestTrue(TEXT("And no more than 3 px"), Font.OutlineSettings.OutlineSize <= 3);
			TestTrue(TEXT("The text reads against its ring"), ContrastRatio(Color::Cream(), Ring) >= 4.5);
			TestTrue(TEXT("The warning reads against its ring"), ContrastRatio(Color::Light(), Ring) >= 4.5);
		}
	}
	const FLinearColor Ring = Color::Ink();
	TestTrue(TEXT("The bar's ring is at least 2 px"), CenizaHudParts::BarRim >= 2.0f);
	TestTrue(TEXT("The frame of the bar is seen against its ring"), ContrastRatio(Color::Cream(), Ring) >= 3.0);
	TestTrue(TEXT("The fill of the bar is seen against its ring"), ContrastRatio(Color::Light(), Ring) >= 3.0);
	TestTrue(TEXT("The life left stands out from the life lost"), ContrastRatio(Color::Light(), CenizaHudParts::BossTrack) >= 4.5);

	// The boss stays in sight under its block, even with the largest text: a fifth of a 1080 screen at most.
	for (const ETextSize Size : {ETextSize::Normal, ETextSize::Large, ETextSize::ExtraLarge})
	{
		const float Height = CenizaHudParts::BossBlockHeight(Size);
		TestTrue(FString::Printf(TEXT("The boss's block is %.0f px: at most 216"), Height), Height <= 0.2f * 1080.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaBossRowsTest, "CenizaYLuz.Boss.Data.GuardianViewRows", BossTestFlags)
bool FCenizaBossRowsTest::RunTest(const FString& Parameters)
{
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, CenizaBalance::BalanceTablePath);
	if (!TestNotNull(TEXT("DT_Balance loads"), Table))
	{
		return false;
	}
	FGuardianViewParams View;
	TArray<FName> Missing;
	TestTrue(TEXT("Every GuardianView row is there"), CenizaBalance::LoadGuardianView(Table, View, &Missing));
	TestEqual(TEXT("Nothing is missing"), Missing.Num(), 0);
	TestTrue(TEXT("The sweep shows its blow before it ends"), View.Sweep.Impact > 0.0 && View.Sweep.Impact < View.Sweep.ActiveEnd);
	TestTrue(TEXT("The core dims before the body fades"), View.DimFrom < View.DimTo && View.ShardHeight < View.ShardLaunchHeight);

	UDataTable* Empty = NewObject<UDataTable>(GetTransientPackage());
	Empty->RowStruct = FCenizaBalanceRow::StaticStruct();
	TArray<FName> AllMissing;
	TestFalse(TEXT("An empty table fails"), CenizaBalance::LoadGuardianView(Empty, View, &AllMissing));
	TestEqual(TEXT("And names every row"), AllMissing.Num(), CenizaBalance::GetRequiredGuardianRows().Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaBossEncounterDataTest, "CenizaYLuz.Boss.Data.BarrierAndCalledEnemies", BossTestFlags)
bool FCenizaBossEncounterDataTest::RunTest(const FString& Parameters)
{
	FGameCatalog Catalog;
	TArray<FString> Errors;
	if (!TestTrue(TEXT("The catalog builds"), CenizaWorldData::LoadCatalog(Catalog, &Errors)))
	{
		return false;
	}
	const FBossRoomDef* Room = Catalog.FindBossRoom(BossIds::Guardian);
	const FGateDef* Crystal = Catalog.FindGate(TEXT("Cueva.Cristal"));
	if (!TestTrue(TEXT("The room and the crystal of its way in"), Room && Crystal))
	{
		return false;
	}
	const FBox2D Door = FindBossDoor(Catalog, *Room);
	TestTrue(TEXT("The barrier stands where the crystal stood"), Door.bIsValid && Door == Crystal->Area);
	const FGuardianEncounterParams& Numbers = Catalog.Encounter;
	// The barrier can only shut behind the whole body, inside the room.
	TestTrue(TEXT("The line clears the doorway"), Numbers.CloseX - Catalog.PlayerRadius >= Door.Max.X);
	TestTrue(TEXT("And is inside the room"), Numbers.CloseX > Room->Area.Min.X && Numbers.CloseX < Room->Area.Max.X);
	TestTrue(TEXT("The second call comes after the change of stage"),
		Numbers.SecondAt > 0.0 && Numbers.SecondAt < Catalog.Guardian.SecondStageAt);
	TestTrue(TEXT("All that is called fits"),
		Numbers.Brumillas + Numbers.Acechadores > 0 && Numbers.Brumillas + Numbers.Acechadores <= Numbers.MaxActive);

	FCenizaArenaData Arena;
	CenizaEnemyData::LoadAll(Arena);
	TestNotNull(TEXT("The Brumilla is an enemy"), Arena.FindEnemy(SummonKinds::Brumilla));
	TestNotNull(TEXT("The Acechador is an enemy"), Arena.FindEnemy(SummonKinds::Acechador));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaBossAssetsTest, "CenizaYLuz.Boss.Assets.GuardianLoadsAndFitsItsMarks", BossTestFlags)
bool FCenizaBossAssetsTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Path : {CenizaGuardianAssets::BodyMeshPath, CenizaGuardianAssets::ArmorMeshPath})
	{
		TestNotNull(*FString::Printf(TEXT("%s loads"), Path), LoadObject<USkeletalMesh>(nullptr, Path));
	}
	for (const TCHAR* Path : {CenizaGuardianAssets::SpikeMeshPath, CenizaGuardianAssets::ShardMeshPath})
	{
		TestNotNull(*FString::Printf(TEXT("%s loads"), Path), LoadObject<UStaticMesh>(nullptr, Path));
	}
	for (const TCHAR* Path :
		{CenizaGuardianAssets::SweepMarkPath, CenizaGuardianAssets::SpikeMarkPath, CenizaGuardianAssets::ShardsMarkPath})
	{
		TestNotNull(*FString::Printf(TEXT("%s loads"), Path), LoadObject<UMaterialInterface>(nullptr, Path));
	}
	for (const TCHAR* Path : {CenizaGuardianAssets::ArmorBreakPath, CenizaGuardianAssets::ReducedArmorBreakPath})
	{
		TestNotNull(*FString::Printf(TEXT("%s loads"), Path), LoadObject<UNiagaraSystem>(nullptr, Path));
	}

	FGuardianViewParams View;
	if (!TestTrue(TEXT("The view numbers load"), CenizaBalance::LoadGuardianView(View)))
	{
		return false;
	}
	double Lengths[GuardianClipCount] = {};
	for (int32 Index = 0; Index < GuardianClipCount; ++Index)
	{
		const FString Path = CenizaGuardianAssets::ClipPath(static_cast<EGuardianClip>(Index));
		const UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, *Path);
		if (TestNotNull(*FString::Printf(TEXT("%s loads"), *Path), Clip))
		{
			Lengths[Index] = Clip->GetPlayLength();
		}
	}
	// The marks of each attack fall inside its clip.
	TestTrue(TEXT("Sweep"), View.Sweep.ActiveEnd < Lengths[static_cast<int32>(EGuardianClip::Sweep)]);
	TestTrue(TEXT("Spikes"), View.Spikes.ActiveEnd < Lengths[static_cast<int32>(EGuardianClip::Spikes)]);
	TestTrue(TEXT("Shards"), View.Shards.ActiveEnd < Lengths[static_cast<int32>(EGuardianClip::Shards)]);
	TestTrue(TEXT("The armour is gone within the stagger clip"), View.ArmorHideAt < Lengths[static_cast<int32>(EGuardianClip::Stagger)]);
	TestTrue(TEXT("The body fades within the defeat clip"), View.FadeFrom < Lengths[static_cast<int32>(EGuardianClip::Defeat)]);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
