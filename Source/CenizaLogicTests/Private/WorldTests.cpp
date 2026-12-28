#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaWorldTest;

CENIZA_WORLD_TEST(FGateFlagTest, "CenizaYLuz.Logic.Gates.StoryFlagOpensItsGate")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TArray<FName> Opened;
	TestTrue(TEXT("Locked by hand"), UseGate(Progress, Catalog, TEXT("G.Blade")) == EGateUse::Locked);
	TestTrue(TEXT("Blade taken"), SetStoryFlag(Progress, Catalog, StoryFlags::BladeTaken, Opened));
	TestTrue(TEXT("Its gate opened"), Opened.Num() == 1 && Opened[0] == FName(TEXT("G.Blade")));
	TestTrue(TEXT("And stays"), Progress.IsGateOpen(TEXT("G.Blade")));
	TestFalse(TEXT("Once"), SetStoryFlag(Progress, Catalog, StoryFlags::BladeTaken, Opened));
	TestFalse(TEXT("Unknown flags are refused"), SetStoryFlag(Progress, Catalog, TEXT("Whatever"), Opened));
	return true;
}

CENIZA_WORLD_TEST(FGatePuzzleTest, "CenizaYLuz.Logic.Gates.SolvedPuzzleOpensItsGate")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TArray<FName> Opened;
	TestTrue(TEXT("Solved"), SolvePuzzle(Progress, Catalog, TEXT("P.Seq"), Opened));
	TestTrue(TEXT("Only its gate"), Opened.Num() == 1 && Opened[0] == FName(TEXT("G.Seq")));
	TestFalse(TEXT("Once"), SolvePuzzle(Progress, Catalog, TEXT("P.Seq"), Opened));
	TestFalse(TEXT("Unknown puzzle"), SolvePuzzle(Progress, Catalog, TEXT("P.Nope"), Opened));
	TestEqual(TEXT("Listed once"), Progress.Puzzles.Num(), 1);
	return true;
}

CENIZA_WORLD_TEST(FGateKeyTest, "CenizaYLuz.Logic.Gates.KeyOpensAndIsUsedUp")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TArray<FName> Opened;
	TestTrue(TEXT("No key"), UseGate(Progress, Catalog, TEXT("G.Key")) == EGateUse::Locked);
	OpenChest(Progress, Catalog, TEXT("C.Key"));
	RefreshGates(Progress, Catalog, Opened);
	TestFalse(TEXT("Carrying it does not open the gate by itself"), Progress.IsGateOpen(TEXT("G.Key")));
	TestTrue(TEXT("Used"), UseGate(Progress, Catalog, TEXT("G.Key")) == EGateUse::Opened);
	TestEqual(TEXT("Key gone"), CountOf(Progress, TEXT("KeyClaro")), 0);
	TestTrue(TEXT("Already open"), UseGate(Progress, Catalog, TEXT("G.Key")) == EGateUse::AlreadyOpen);
	TestTrue(TEXT("Unknown gate"), UseGate(Progress, Catalog, TEXT("G.Nope")) == EGateUse::Unknown);
	return true;
}

CENIZA_WORLD_TEST(FBeaconRestTest, "CenizaYLuz.Logic.Beacon.RestHealsSavesAndMarksTheWayBack")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	const FRestResult Result = RestAtBeacon(Progress, Catalog, TEXT("B.Clearing"), 5);
	TestTrue(TEXT("Rested"), Result.bRested);
	TestEqual(TEXT("Full life"), Progress.Quarters, 16);
	TestEqual(TEXT("Healed"), Result.Healed, 11);
	TestTrue(TEXT("Save and enemies back"), Result.bSave && Result.bResetEnemies);
	TestTrue(TEXT("Beacon"), Progress.Beacon == FName(TEXT("B.Clearing")));
	TestTrue(TEXT("Place"), Progress.Place == FPlace{TEXT("Woods"), TEXT("Clearing")});
	return true;
}

CENIZA_WORLD_TEST(FBeaconFractionTest, "CenizaYLuz.Logic.Beacon.HealFractionIsRespected")
{
	FGameCatalog Catalog = MakeCatalog();
	Catalog.Economy.BeaconHealFraction = 0.25;
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TestEqual(TEXT("A quarter of 16"), RestAtBeacon(Progress, Catalog, TEXT("B.Plaza"), 2).Healed, 4);
	TestEqual(TEXT("Added to what was left"), Progress.Quarters, 6);
	TestEqual(TEXT("Never above the maximum"), RestAtBeacon(Progress, Catalog, TEXT("B.Plaza"), 15).Healed, 1);
	return true;
}

CENIZA_WORLD_TEST(FBeaconRefusedTest, "CenizaYLuz.Logic.Beacon.NoRestWhenFallenOrUnknown")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	const FProgress Before = Progress;
	TestFalse(TEXT("Fallen"), RestAtBeacon(Progress, Catalog, TEXT("B.Plaza"), 0).bRested);
	TestFalse(TEXT("Unknown"), RestAtBeacon(Progress, Catalog, TEXT("B.Nope"), 4).bRested);
	TestTrue(TEXT("Unchanged"), Progress == Before);
	return true;
}

CENIZA_WORLD_TEST(FBeaconRespawnTest, "CenizaYLuz.Logic.Beacon.FallingKeepsSparksAndItems")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Rich(Catalog, 90);
	RestAtBeacon(Progress, Catalog, TEXT("B.Clearing"), 16);
	OpenChest(Progress, Catalog, TEXT("C.Potion"));
	EnterZone(Progress, Catalog, {TEXT("Village"), TEXT("FromWoods")});
	Progress.Quarters = 1;
	const FInventory Carried = Progress.Inventory;
	const FRespawnResult Result = Respawn(Progress, Catalog);
	TestTrue(TEXT("Back at the beacon"), Result.Place == FPlace{TEXT("Woods"), TEXT("Clearing")} && Progress.Place == Result.Place);
	TestEqual(TEXT("Full life"), Progress.Quarters, 16);
	TestTrue(TEXT("Enemies back"), Result.bResetEnemies);
	TestTrue(TEXT("Nothing lost"), Progress.Inventory == Carried && Progress.IsChestOpen(TEXT("C.Potion")));
	return true;
}

CENIZA_WORLD_TEST(FBeaconNoneTest, "CenizaYLuz.Logic.Beacon.BeforeAnyBeaconBackToTheWayIntoTheZone")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	EnterZone(Progress, Catalog, {TEXT("Woods"), TEXT("FromVillage")});
	Progress.Quarters = 1;
	const FRespawnResult Result = Respawn(Progress, Catalog);
	TestTrue(TEXT("Where the zone was come into"), Result.Place == FPlace{TEXT("Woods"), TEXT("FromVillage")});
	TestTrue(TEXT("And it is noted"), Progress.Place == Result.Place);
	TestEqual(TEXT("Full life"), Progress.Quarters, MaxQuarters(Progress, Catalog));
	TestTrue(TEXT("Enemies back"), Result.bResetEnemies);
	return true;
}

CENIZA_WORLD_TEST(FBeaconNewGameTest, "CenizaYLuz.Logic.Beacon.ANewGameComesBackToTheStart")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TestTrue(TEXT("Start"), Respawn(Progress, Catalog).Place == FPlace{TEXT("Village"), TEXT("Start")});
	return true;
}

CENIZA_WORLD_TEST(FBeaconBadPlaceTest, "CenizaYLuz.Logic.Beacon.AnUnknownPlaceComesBackToTheStart")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FPlace Start{TEXT("Village"), TEXT("Start")};
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	Progress.Place = {TEXT("Woods"), TEXT("Nowhere")};
	TestTrue(TEXT("Unknown arrival point"), Respawn(Progress, Catalog).Place == Start);
	Progress.Place = {TEXT("Woods"), TEXT("Plaza")};
	TestTrue(TEXT("Arrival point of another zone"), Respawn(Progress, Catalog).Place == Start);
	Progress.Place = {TEXT("Moon"), TEXT("Start")};
	TestTrue(TEXT("Unknown zone"), Respawn(Progress, Catalog).Place == Start);
	Progress.Place = FPlace();
	Progress.Beacon = TEXT("B.Nope");
	TestTrue(TEXT("No place and an unknown beacon"), Respawn(Progress, Catalog).Place == Start);
	return true;
}

CENIZA_WORLD_TEST(FBeaconOverZoneTest, "CenizaYLuz.Logic.Beacon.ABeaconWinsOverTheWayIntoAnotherZone")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	RestAtBeacon(Progress, Catalog, TEXT("B.Plaza"), 8);
	EnterZone(Progress, Catalog, {TEXT("Woods"), TEXT("FromVillage")});
	TestTrue(TEXT("The beacon"), Respawn(Progress, Catalog).Place == FPlace{TEXT("Village"), TEXT("Plaza")});
	return true;
}

CENIZA_WORLD_TEST(FEnterZoneTest, "CenizaYLuz.Logic.Progress.EnterZoneNeedsARealArrivalPoint")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TestTrue(TEXT("Real"), EnterZone(Progress, Catalog, {TEXT("Woods"), TEXT("FromVillage")}));
	TestFalse(TEXT("Wrong entry"), EnterZone(Progress, Catalog, {TEXT("Woods"), TEXT("Plaza")}));
	TestFalse(TEXT("Wrong zone"), EnterZone(Progress, Catalog, {TEXT("Moon"), TEXT("Start")}));
	TestTrue(TEXT("Stays"), Progress.Place == FPlace{TEXT("Woods"), TEXT("FromVillage")});
	return true;
}

CENIZA_WORLD_TEST(FInteractReachTest, "CenizaYLuz.Logic.Interact.ReachDependsOnTheThing")
{
	const FGameCatalog Catalog = MakeCatalog();
	FInteractable Item;
	Item.HalfSize = 240.0;
	Item.Kind = EInteractKind::Gate;
	TestEqual(TEXT("Gate"), InteractReach(Item, Catalog.Interact), 360.0);
	Item.HalfSize = 100.0;
	Item.Kind = EInteractKind::Block;
	TestEqual(TEXT("Block"), InteractReach(Item, Catalog.Interact), 190.0);
	Item.Kind = EInteractKind::Altar;
	TestEqual(TEXT("Altar"), InteractReach(Item, Catalog.Interact), 250.0);
	Item.Kind = EInteractKind::Npc;
	TestEqual(TEXT("The rest"), InteractReach(Item, Catalog.Interact), 200.0);
	return true;
}

CENIZA_WORLD_TEST(FInteractNearestTest, "CenizaYLuz.Logic.Interact.MostMarginWins")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	const FInteractable Items[] = {
		{EInteractKind::Gate, TEXT("G.Key"), FName(), INDEX_NONE, FVector2D(200.0, 0.0), 320.0},
		{EInteractKind::Chest, TEXT("C.Key"), FName(), INDEX_NONE, FVector2D(-150.0, 0.0), 0.0},
	};
	// The gate is farther (200 of 440) than the chest (150 of 200) and still has more margin.
	TestEqual(TEXT("Gate"), FindInteractable(Items, FVector2D::ZeroVector, Catalog.Interact, Progress), 0);
	TestEqual(TEXT("Next to the chest"), FindInteractable(Items, FVector2D(-140.0, 0.0), Catalog.Interact, Progress), 1);
	TestEqual(
		TEXT("Nothing near"), FindInteractable(Items, FVector2D(0.0, 2000.0), Catalog.Interact, Progress), static_cast<int32>(INDEX_NONE));
	return true;
}

CENIZA_WORLD_TEST(FInteractSpentTest, "CenizaYLuz.Logic.Interact.SpentThingsAreNotOffered")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TArray<FName> Opened;
	const FInteractable Chest{EInteractKind::Chest, TEXT("C.Sparks")};
	const FInteractable Altar{EInteractKind::Altar, TEXT("Altar")};
	const FInteractable Gate{EInteractKind::Gate, TEXT("G.Blade")};
	const FInteractable Block{EInteractKind::Block, FName(), TEXT("P.Blocks"), 0};
	const FInteractable Sign{EInteractKind::Sign, TEXT("S.Blocks")};
	for (const FInteractable* Item : {&Chest, &Altar, &Gate, &Block, &Sign})
	{
		TestTrue(TEXT("Offered at first"), IsInteractableAvailable(*Item, Progress));
	}
	OpenChest(Progress, Catalog, TEXT("C.Sparks"));
	SetStoryFlag(Progress, Catalog, StoryFlags::BladeTaken, Opened);
	SolvePuzzle(Progress, Catalog, TEXT("P.Blocks"), Opened);
	TestFalse(TEXT("Open chest"), IsInteractableAvailable(Chest, Progress));
	TestFalse(TEXT("Taken Blade"), IsInteractableAvailable(Altar, Progress));
	TestFalse(TEXT("Open gate"), IsInteractableAvailable(Gate, Progress));
	TestFalse(TEXT("Solved block"), IsInteractableAvailable(Block, Progress));
	TestTrue(TEXT("The hint stays in sight"), IsInteractableAvailable(Sign, Progress));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
