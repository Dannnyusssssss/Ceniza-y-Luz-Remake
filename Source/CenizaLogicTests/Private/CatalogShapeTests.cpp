#include "CenizaAbilityTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

namespace
{
	/** True if a change to the test world is reported as wrong. */
	bool IsRefused(TFunctionRef<void(FGameCatalog&)> Change)
	{
		FGameCatalog Catalog = MakeAbilityCatalog();
		Change(Catalog);
		TArray<FString> Errors;
		return !ValidateCatalog(Catalog, Errors) && !Errors.IsEmpty();
	}

	const double NaN = std::numeric_limits<double>::quiet_NaN();
} // namespace

CENIZA_WORLD_TEST(FShapeAbilityRangesTest, "CenizaYLuz.Logic.Catalog.AbilityNumbersOutOfRange")
{
	TestTrue(TEXT("Dash too short for the cracks"), IsRefused([](FGameCatalog& C) { C.Dash.Distance = 400.0; }));
	TestTrue(TEXT("Dash NaN"), IsRefused([](FGameCatalog& C) { C.Dash.Distance = NaN; }));
	TestTrue(TEXT("Pulse without wait"), IsRefused([](FGameCatalog& C) { C.Pulse.Cooldown = 0.0; }));
	TestTrue(TEXT("Wide aim"), IsRefused([](FGameCatalog& C) { C.Pulse.AimHalfAngle = 3.0; }));
	TestTrue(TEXT("Torches nobody can hit"), IsRefused([](FGameCatalog& C) { C.Pulse.PieceRadius = 0.0; }));
	TestTrue(TEXT("Shot in the sky"), IsRefused([](FGameCatalog& C) { C.Pulse.ShotHeight = 500.0; }));
	TestTrue(TEXT("Shot height NaN"), IsRefused([](FGameCatalog& C) { C.Pulse.ShotHeight = NaN; }));
	TestTrue(TEXT("Player without size"), IsRefused([](FGameCatalog& C) { C.PlayerRadius = 0.0; }));
	return true;
}

CENIZA_WORLD_TEST(FShapeGuardianRangesTest, "CenizaYLuz.Logic.Catalog.GuardianNumbersOutOfRange")
{
	TestTrue(TEXT("No health"), IsRefused([](FGameCatalog& C) { C.Guardian.MaxHealth = 0.0; }));
	TestTrue(TEXT("NaN speed"), IsRefused([](FGameCatalog& C) { C.Guardian.Speed = NaN; }));
	TestTrue(TEXT("A warning too short to be seen"), IsRefused([](FGameCatalog& C) { C.Guardian.Sweep.Windup = 0.1; }));
	TestTrue(TEXT("No pattern"), IsRefused([](FGameCatalog& C) { C.Guardian.Stage2.Reset(); }));
	TestTrue(TEXT("Too many shards"), IsRefused([](FGameCatalog& C) { C.Guardian.Shards.Count = 1000; }));
	TestTrue(TEXT("Sparks upside down"), IsRefused([](FGameCatalog& C) { C.Guardian.SparksMin = 70; }));
	EGuardianAttack Attack;
	TestTrue(TEXT("Names"), ParseGuardianAttack(TEXT("spikes"), Attack) && Attack == EGuardianAttack::Spikes);
	TestFalse(TEXT("Unknown name"), ParseGuardianAttack(TEXT("laser"), Attack));
	return true;
}

CENIZA_WORLD_TEST(FShapeThingsTest, "CenizaYLuz.Logic.Catalog.BadShrinesRoomsAndGates")
{
	TestTrue(TEXT("Unknown ability"), IsRefused([](FGameCatalog& C) { C.Shrines[0].Ability = TEXT("Flight"); }));
	TestTrue(TEXT("Shrine outside"), IsRefused([](FGameCatalog& C) { C.Shrines[0].Position = FVector2D(9000.0, 0.0); }));
	TestTrue(TEXT("Shrine twice"), IsRefused([](FGameCatalog& C) { C.Shrines[1].Id = C.Shrines[0].Id; }));
	TestTrue(TEXT("Unknown boss"), IsRefused([](FGameCatalog& C) { C.BossRooms[0].Id = TEXT("Regent"); }));
	TestTrue(TEXT("Boss outside its room"), IsRefused([](FGameCatalog& C) { C.BossRooms[0].Position = FVector2D::ZeroVector; }));
	TestTrue(TEXT("Room without the boss"), IsRefused([](FGameCatalog& C) { C.bHasGuardian = false; }));
	TestTrue(TEXT("Crystal with a target"), IsRefused([](FGameCatalog& C) { C.Gates[3].Target = TEXT("P.Blocks"); }));
	TestTrue(TEXT("Sealed without words"), IsRefused([](FGameCatalog& C) { C.Gates[5].Target = NAME_None; }));
	TestTrue(TEXT("Gate without place"), IsRefused([](FGameCatalog& C) { C.Gates[0].Area = FBox2D(ForceInit); }));
	return true;
}

CENIZA_WORLD_TEST(FShapeGroundTest, "CenizaYLuz.Logic.Catalog.BadGroundOfAZone")
{
	TestTrue(TEXT("Low ceiling"), IsRefused([](FGameCatalog& C) { C.Zones[1].CeilingHeight = 100.0; }));
	TestTrue(TEXT("Broken wall"), IsRefused([](FGameCatalog& C) { C.Zones[0].Walls.Add(FBox2D(ForceInit)); }));
	TestTrue(TEXT("Arrival over a crack"), IsRefused([](FGameCatalog& C) { C.Zones[1].EntryPositions[0] = FVector2D::ZeroVector; }));
	TestTrue(TEXT("Arrival in a wall"), IsRefused([](FGameCatalog& C) { C.Zones[0].EntryPositions[0] = FVector2D(0.0, 600.0); }));
	TestTrue(TEXT("Arrival without place"), IsRefused([](FGameCatalog& C) { C.Zones[0].EntryPositions.Pop(); }));
	TestTrue(TEXT("Chest without place"), IsRefused([](FGameCatalog& C) { C.Chests[0].bPlaced = false; }));
	TestTrue(TEXT("Switch without place"), IsRefused([](FGameCatalog& C) { C.Puzzles[1].SwitchPositions.Pop(); }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
