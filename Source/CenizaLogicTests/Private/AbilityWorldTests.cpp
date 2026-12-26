#include "CenizaAbilityTestWorld.h"
#include "CenizaObjectives.h"
#include "CenizaZone.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

CENIZA_WORLD_TEST(FAbilityLearnTest, "CenizaYLuz.Logic.Abilities.LearntOnceAtTheirShrine")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	FProgress Progress = Fresh(Catalog);
	TArray<FName> Opened;
	FInteractable Shrine{EInteractKind::Shrine, TEXT("S.Pulse")};
	Shrine.Ability = AbilityIds::Pulse;
	TestTrue(TEXT("Offered"), IsInteractableAvailable(Shrine, Progress));
	TestEqual(TEXT("Its prompt"), PromptTextFor(Shrine, Progress, Catalog), FName(TEXT("Prompt.Shrine.Pulse")));
	TestEqual(TEXT("Reached like the altar"), InteractReach(Shrine, Catalog.Interact), 250.0);
	TestTrue(TEXT("Learnt"), LearnAbility(Progress, Catalog, AbilityIds::Pulse, Opened));
	TestFalse(TEXT("Only once"), LearnAbility(Progress, Catalog, AbilityIds::Pulse, Opened));
	TestFalse(TEXT("No such ability"), LearnAbility(Progress, Catalog, TEXT("Flight"), Opened));
	TestFalse(TEXT("Spent"), IsInteractableAvailable(Shrine, Progress));
	TestTrue(TEXT("Has it"), Progress.HasAbility(AbilityIds::Pulse) && !Progress.HasAbility(AbilityIds::Dash));
	Shrine.Ability = AbilityIds::Dash;
	TestEqual(TEXT("The other prompt"), PromptTextFor(Shrine, Progress, Catalog), FName(TEXT("Prompt.Shrine.Dash")));
	return true;
}

CENIZA_WORLD_TEST(FAbilityCrystalTest, "CenizaYLuz.Logic.Abilities.OnlyBrokenCrystalOpens")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	FProgress Progress = Fresh(Catalog);
	TArray<FName> Opened;
	TestTrue(TEXT("A key does not open crystal"), UseGate(Progress, Catalog, TEXT("G.Crystal")) == EGateUse::Locked);
	RefreshGates(Progress, Catalog, Opened);
	TestFalse(TEXT("Nothing opens it by itself"), Progress.IsGateOpen(TEXT("G.Crystal")));
	const FName Broken[] = {TEXT("G.Sealed"), TEXT("G.Boss"), TEXT("Nothing"), TEXT("G.Crystal"), TEXT("G.Crystal")};
	ShatterGates(Progress, Catalog, Broken, Opened);
	TestTrue(TEXT("Only the crystal, once"), Progress.Gates.Num() == 1 && Progress.IsGateOpen(TEXT("G.Crystal")));
	TestEqual(TEXT("Told once"), Opened.Num(), 1);
	TestEqual(TEXT("Its words"), GateOpenText(*Catalog.FindGate(TEXT("G.Crystal"))), FName(TEXT("World.GateShattered")));
	return true;
}

CENIZA_WORLD_TEST(FAbilityBossGateTest, "CenizaYLuz.Logic.Abilities.BeatingTheBossOpensItsDoorNotTheSealedOne")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	FProgress Progress = Fresh(Catalog);
	TArray<FName> Opened;
	TestFalse(TEXT("No such boss"), DefeatBoss(Progress, Catalog, TEXT("Regent"), Opened));
	TestTrue(TEXT("Beaten"), DefeatBoss(Progress, Catalog, BossIds::Guardian, Opened));
	TestFalse(TEXT("Once"), DefeatBoss(Progress, Catalog, BossIds::Guardian, Opened));
	TestTrue(TEXT("Its door"), Progress.IsGateOpen(TEXT("G.Boss")) && Opened.Num() == 1);
	TestTrue(TEXT("The sealed one stays"),
		UseGate(Progress, Catalog, TEXT("G.Sealed")) == EGateUse::Locked && !Progress.IsGateOpen(TEXT("G.Sealed")));
	TestEqual(TEXT("A sealed door says its own words"), GateLockedText(*Catalog.FindGate(TEXT("G.Sealed"))), FName(TEXT("World.Sealed")));
	TestEqual(TEXT("Boss door"), GateLockedText(*Catalog.FindGate(TEXT("G.Boss"))), FName(TEXT("World.GateLocked.Boss")));
	TestEqual(TEXT("Crystal"), GateLockedText(*Catalog.FindGate(TEXT("G.Crystal"))), FName(TEXT("World.GateLocked.Shatter")));
	return true;
}

CENIZA_WORLD_TEST(FAbilityObstaclesTest, "CenizaYLuz.Logic.Abilities.ObstaclesFollowTheProgress")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	FProgress Progress = Fresh(Catalog);
	FZoneObstacles Obstacles;
	BuildObstacles(Catalog, TEXT("Cave"), Progress, Obstacles);
	const int32 Walls = Catalog.FindZone(TEXT("Cave"))->Walls.Num();
	TestEqual(TEXT("Walls and shut doors"), Obstacles.Solids.Num(), Walls + 3);
	TestEqual(TEXT("Crystal apart"), Obstacles.Barriers.Num(), 1);
	TestEqual(TEXT("All together"), Obstacles.AllSolids.Num(), Walls + 4);
	TestEqual(TEXT("The crack"), Obstacles.CrackWorld().Cracks.Num(), 1);
	Progress.Gates = {TEXT("G.Crystal"), TEXT("G.Prisms")};
	BuildObstacles(Catalog, TEXT("Cave"), Progress, Obstacles);
	TestTrue(TEXT("Broken and open ones are gone"), Obstacles.Barriers.IsEmpty() && Obstacles.Solids.Num() == Walls + 2);
	BuildObstacles(Catalog, TEXT("Nowhere"), Progress, Obstacles);
	TestTrue(TEXT("Unknown zone: nothing"), Obstacles.Solids.IsEmpty() && Obstacles.Cracks.IsEmpty());
	return true;
}

CENIZA_WORLD_TEST(FTravelMissingMapTest, "CenizaYLuz.Logic.Travel.NeverToAZoneWithoutALevel")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	FProgress Progress = Fresh(Catalog);
	const FProgress Before = Progress;
	TestFalse(TEXT("No level"), TravelTo(Progress, Catalog, {TEXT("Cave"), TEXT("FromMarsh")}, false));
	TestTrue(TEXT("Nothing changed"), Progress == Before);
	TestFalse(TEXT("No such arrival point"), TravelTo(Progress, Catalog, {TEXT("Cave"), TEXT("Nowhere")}, true));
	TestTrue(TEXT("With its level"), TravelTo(Progress, Catalog, {TEXT("Cave"), TEXT("FromMarsh")}, true));
	TestTrue(TEXT("There"), Progress.Place == FPlace{TEXT("Cave"), TEXT("FromMarsh")});
	return true;
}

CENIZA_WORLD_TEST(FTravelExitByTheWallTest, "CenizaYLuz.Logic.Travel.AnExitBehindTheWallOfTheEdgeIsReached")
{
	// The west way of the cave: the unseen wall of the edge stops the middle of the body 10 cm short of the area.
	const FBox2D Area = MakeBox(FVector2D(-3940.0, 0.0), 60.0, 360.0);
	const FVector2D Stopped(-3870.0, 0.0);
	TestFalse(TEXT("The middle of the body stays out"), Area.IsInside(Stopped));
	TestTrue(TEXT("The body touches it"), TouchesExit(Area, Stopped, 40.0));
	TestFalse(TEXT("Not from a step away"), TouchesExit(Area, FVector2D(-3820.0, 0.0), 40.0));
	TestFalse(TEXT("Nor beside it"), TouchesExit(Area, FVector2D(-3940.0, 420.0), 40.0));
	return true;
}

CENIZA_WORLD_TEST(FTravelLeaveTest, "CenizaYLuz.Logic.Travel.ASavedZoneWithoutLevelGoesBack")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	const auto OnlyMarsh = [](FName Zone) { return Zone == FName(TEXT("Marsh")); };
	FProgress Progress = Fresh(Catalog);
	TestFalse(TEXT("Its zone has a level"), LeaveMissingZone(Progress, Catalog, OnlyMarsh));
	Progress.Place = {TEXT("Cave"), TEXT("Far")};
	Progress.Beacon = TEXT("B.Marsh");
	TestTrue(TEXT("Moved"), LeaveMissingZone(Progress, Catalog, OnlyMarsh));
	TestTrue(TEXT("To the beacon"), Progress.Place == FPlace{TEXT("Marsh"), TEXT("Start")});
	Progress.Place = {TEXT("Cave"), TEXT("Far")};
	Progress.Beacon = TEXT("B.Far");
	TestTrue(TEXT("Moved again"), LeaveMissingZone(Progress, Catalog, OnlyMarsh));
	TestTrue(TEXT("A beacon without level: to the start"), Progress.Place == FPlace{TEXT("Marsh"), TEXT("Start")});
	TestEqual(TEXT("The beacon is kept"), Progress.Beacon, FName(TEXT("B.Far")));
	return true;
}

CENIZA_WORLD_TEST(FObjectiveOrderTest, "CenizaYLuz.Logic.Objectives.InTheOrderOfTheAdventure")
{
	FProgress Progress;
	Progress.Place.Zone = TEXT("Lumbre");
	const auto Expect = [this, &Progress](const TCHAR* Key) { TestEqual(FString(Key), CurrentObjective(Progress), FName(Key)); };
	Expect(TEXT("Objective.Blade"));
	Progress.Flags.Add(StoryFlags::BladeTaken);
	Expect(TEXT("Objective.Forest"));
	Progress.Place.Zone = TEXT("Bosque");
	Expect(TEXT("Objective.Blocks"));
	Progress.Puzzles.Add(TEXT("Bosque.Bloque"));
	Expect(TEXT("Objective.Key"));
	Progress.Chests.Add(TEXT("Bosque.Llave"));
	Expect(TEXT("Objective.Clearing"));
	Progress.Gates.Add(TEXT("Bosque.PuertaClaro"));
	Expect(TEXT("Objective.Seal"));
	Progress.Chests.Add(TEXT("Bosque.Sello"));
	Expect(TEXT("Objective.Mist"));
	Progress.Gates.Add(TEXT("Bosque.Bruma"));
	Expect(TEXT("Objective.MarshBlocks"));
	Progress.Puzzles.Add(TEXT("Cienaga.Bloques"));
	Expect(TEXT("Objective.Pulse"));
	Progress.Abilities.Add(AbilityIds::Pulse);
	Expect(TEXT("Objective.Torches"));
	Progress.Puzzles.Add(TEXT("Cienaga.Antorchas"));
	Expect(TEXT("Objective.Cave"));
	Progress.Place.Zone = TEXT("Cueva");
	Expect(TEXT("Objective.Prisms"));
	Progress.Puzzles.Add(TEXT("Cueva.Prismas"));
	Expect(TEXT("Objective.Impulse"));
	Progress.Abilities.Add(AbilityIds::Dash);
	Expect(TEXT("Objective.Crack"));
	Progress.Gates.Add(TEXT("Cueva.Cristal"));
	Expect(TEXT("Objective.Guardian"));
	Progress.Bosses.Add(BossIds::Guardian);
	Expect(TEXT("Objective.FortressSealed"));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
