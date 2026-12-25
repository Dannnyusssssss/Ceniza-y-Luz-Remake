#include "CenizaBalance.h"
#include "CenizaDataRows.h"
#include "CenizaEnemyAssets.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags HealthDataFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FCenizaBalanceRow HealthRow(float Value, float Min, float Max)
	{
		FCenizaBalanceRow Row;
		Row.Value = Value;
		Row.Min = Min;
		Row.Max = Max;
		return Row;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHealthTuningTest, "CenizaYLuz.Data.Health.ReadsTheBalance", HealthDataFlags)
bool FHealthTuningTest::RunTest(const FString& Parameters)
{
	const UDataTable* Balance = LoadObject<UDataTable>(nullptr, CenizaBalance::BalanceTablePath);
	if (!TestNotNull(TEXT("DT_Balance loads"), Balance))
	{
		return false;
	}
	FCenizaHealthTuning Tuning;
	TArray<FString> Errors;
	TestTrue(TEXT("The health rows read cleanly"), CenizaBalance::LoadHealthTuning(Balance, Tuning, &Errors));
	TestEqual(TEXT("No errors"), Errors.Num(), 0);
	TestEqual(TEXT("Four hearts to start"), Tuning.Params.StartHearts, 4);
	TestEqual(TEXT("Four quarters a heart"), Tuning.Params.QuartersPerHeart, 4);
	TestEqual(TEXT("A second of grace after a hit"), Tuning.Params.InvulnerableAfterHit, 1.0, 1e-6);
	TestEqual(TEXT("Reduced damage is half"), Tuning.Params.ReducedDamageFactor, 0.5, 1e-6);
	TestEqual(TEXT("The death screen waits 1.2 s"), Tuning.DeathScreenDelay, 1.2, 1e-6);

	// The numbers make a working player: it starts with all its health and can be hurt.
	Ceniza::FPlayerHealth Health;
	Health.Reset(Tuning.Params);
	TestEqual(TEXT("Sixteen quarters"), Health.GetMaxQuarters(), 16);
	TestEqual(TEXT("Full health"), Health.GetQuarters(), 16);

	FCenizaLockMarkerTuning Marker;
	TArray<FName> Missing;
	TestTrue(TEXT("The lock mark rows exist"), CenizaBalance::LoadLockMarkerTuning(Balance, Marker, &Missing));
	TestTrue(TEXT("The mark keeps a size up close"), Marker.ReferenceDepth > 0.0);
	TestTrue(TEXT("The mark floats above the head"), Marker.Height > 0.0);
	TestTrue(TEXT("The mark can bob"), Marker.BobAmplitude > 0.0 && Marker.BobSpeed > 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHealthTuningSafeTest, "CenizaYLuz.Data.Health.BadDataKeepsSafeValues", HealthDataFlags)
bool FHealthTuningSafeTest::RunTest(const FString& Parameters)
{
	UDataTable* Table = NewObject<UDataTable>(GetTransientPackage());
	Table->RowStruct = FCenizaBalanceRow::StaticStruct();
	// One number out of its range, one good, the rest missing.
	Table->AddRow(TEXT("Health.StartHearts"), HealthRow(99.0f, 1.0f, 20.0f));
	Table->AddRow(TEXT("Health.KnockbackSpeed"), HealthRow(300.0f, 0.0f, 2000.0f));

	AddExpectedError(TEXT("Balance row"), EAutomationExpectedErrorFlags::Contains, 0);
	AddExpectedError(TEXT("DT_Balance is not available"), EAutomationExpectedErrorFlags::Contains, 0);
	FCenizaHealthTuning Tuning;
	TArray<FString> Errors;
	TestFalse(TEXT("It reports the trouble"), CenizaBalance::LoadHealthTuning(Table, Tuning, &Errors));
	TestTrue(TEXT("With a message for each problem"), Errors.Num() >= 6);
	TestEqual(TEXT("The bad number keeps a safe value: four hearts"), Tuning.Params.StartHearts, 4);
	TestEqual(TEXT("A good number is used"), Tuning.Params.KnockbackSpeed, 300.0, 1e-6);
	TestTrue(TEXT("The player can still be hurt (it has health and a push time)"),
		Tuning.Params.QuartersPerHeart > 0 && Tuning.Params.KnockbackTime > 0.0);

	FCenizaHealthTuning NoTable;
	TestFalse(TEXT("Without a table"), CenizaBalance::LoadHealthTuning(nullptr, NoTable, nullptr));
	TestEqual(TEXT("Safe hearts"), NoTable.Params.StartHearts, 4);
	TestTrue(TEXT("Safe delay"), NoTable.DeathScreenDelay > 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLockMarkerAssetsTest, "CenizaYLuz.Enemies.Assets.LockMarker", HealthDataFlags)
bool FLockMarkerAssetsTest::RunTest(const FString& Parameters)
{
	TestNotNull(TEXT("SM_LockOnMarker loads"), LoadObject<UStaticMesh>(nullptr, CenizaEnemyAssets::LockMarkerMeshPath));
	TestNotNull(TEXT("MI_LockOn loads"), LoadObject<UMaterialInterface>(nullptr, CenizaEnemyAssets::LockMarkerMaterialPath));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
