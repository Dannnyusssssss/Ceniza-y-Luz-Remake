#pragma once

#include "CoreMinimal.h"

#include "CenizaGuardian.h"
#include "CenizaObstacles.h"
#include "CenizaWorldTestSupport.h"

/**
 * A made-up marsh and cave with both abilities, crystal, cracks, a boss and a sealed door, to test them without the data of the
 * game. The chain: blocks open the altar of the Pulse, torches open the way to the cave, a great crack needs the Dash, prisms
 * open the altar of the Dash, the Guardian opens the last door.
 */
namespace CenizaAbilityTest
{
	using namespace Ceniza;
	using CenizaWorldTest::MakeCatalog;

	inline constexpr double TestDt = 1.0 / 60.0;

	inline FPulseParams PulseNumbers()
	{
		return {1.1, 2.2, 2200.0, 2000.0, 32.0, 14.0, 0.3, 70.0, 110.0};
	}

	inline FDashParams DashNumbers()
	{
		return {1.8, 650.0, 0.24, 60.0};
	}

	inline FGuardianParams GuardianNumbers()
	{
		FGuardianParams P;
		P.MaxHealth = 420.0;
		P.Radius = 130.0;
		P.Speed = 210.0;
		P.Awaken = 1.8;
		P.Stalk = 1.3;
		P.Stage2Stalk = 0.9;
		P.StalkMaxFactor = 3.0;
		P.StalkTurnRate = 2.4;
		P.WindupTurnRate = 2.0;
		P.WindupTrackShare = 0.6;
		P.SweepApproach = 360.0;
		P.RangedApproach = 700.0;
		P.FarDistance = 600.0;
		P.FarSpeed = 420.0;
		P.FarStalk = 0.7;
		P.FarSpikesLead = 0.9;
		P.SecondStageAt = 0.5;
		P.Shielding = 1.8;
		P.Stagger = 3.2;
		P.StaggerDamageFactor = 1.5;
		P.ArmorDownTime = 10.0;
		P.Dissolve = 2.6;
		P.DashHitMargin = 90.0;
		P.LeaveMargin = 150.0;
		P.SparksMin = 40;
		P.SparksMax = 60;
		P.Stage1 = {EGuardianAttack::Sweep, EGuardianAttack::Sweep, EGuardianAttack::Spikes};
		P.Stage2 = {EGuardianAttack::Shards, EGuardianAttack::Sweep, EGuardianAttack::Spikes};
		P.Far = {EGuardianAttack::Shards, EGuardianAttack::Spikes};
		P.Sweep.Windup = 1.15;
		P.Sweep.Active = 0.45;
		P.Sweep.Recover = 1.5;
		P.Sweep.Damage = 4.0;
		P.Sweep.Reach = 440.0;
		P.Sweep.HalfArc = 1.35;
		P.Spikes.Windup = 1.35;
		P.Spikes.Active = 0.5;
		P.Spikes.Recover = 1.1;
		P.Spikes.Damage = 3.0;
		P.Spikes.Radius = 170.0;
		P.Spikes.Count = 4;
		P.Spikes.Spread = 260.0;
		P.Spikes.EdgeMargin = 100.0;
		P.Shards.Windup = 1.0;
		P.Shards.Active = 0.3;
		P.Shards.Recover = 1.0;
		P.Shards.Damage = 2.0;
		P.Shards.Count = 5;
		P.Shards.Arc = 0.95;
		P.Shards.Speed = 900.0;
		P.Shards.Radius = 34.0;
		P.Shards.Lifetime = 2.6;
		return P;
	}

	inline FBox2D Box(double X, double Y, double HalfX, double HalfY)
	{
		return MakeBox(FVector2D(X, Y), HalfX, HalfY);
	}

	inline FGateDef Gate(const TCHAR* Id, const TCHAR* Zone, EGateKind Kind, FName Target, const FBox2D& Area)
	{
		FGateDef Def{FName(Id), FName(Zone), Kind, Target};
		Def.Area = Area;
		return Def;
	}

	inline FChestDef Chest(const TCHAR* Id, const TCHAR* Zone, double X, double Y)
	{
		FChestDef Def{FName(Id), FName(Zone), TEXT("Sparks"), 5};
		Def.Position = FVector2D(X, Y);
		Def.bPlaced = true;
		return Def;
	}

	inline FExitDef Exit(const TCHAR* Id, const TCHAR* Zone, const TCHAR* ToZone, const TCHAR* ToEntry, const FBox2D& Area)
	{
		FExitDef Def{FName(Id), FName(Zone), FName(ToZone), FName(ToEntry)};
		Def.Area = Area;
		return Def;
	}

	/** A small room open downwards, its door to be put in the gap: two sides and the back. */
	inline void AddAlcove(TArray<FBox2D>& Walls, double X, double Y)
	{
		Walls.Add(Box(X - 210.0, Y, 10.0, 250.0));
		Walls.Add(Box(X + 210.0, Y, 10.0, 250.0));
		Walls.Add(Box(X, Y + 260.0, 220.0, 10.0));
	}

	/** A wall across the zone at X with a door of 300 cm at its middle. */
	inline void AddDivider(TArray<FBox2D>& Walls, double X)
	{
		Walls.Add(Box(X, 575.0, 20.0, 425.0));
		Walls.Add(Box(X, -575.0, 20.0, 425.0));
	}

	inline FPuzzleDef PulsePuzzle(const TCHAR* Id, const TCHAR* Zone, EPuzzlePiece Piece, const TArray<FVector2D>& Places)
	{
		FPuzzleDef Def;
		Def.Id = FName(Id);
		Def.Zone = FName(Zone);
		Def.HintSign = TEXT("S.Hint");
		Def.Kind = EPuzzleKind::Sequence;
		Def.Piece = Piece;
		for (int32 Index = 0; Index < Places.Num(); ++Index)
		{
			Def.Switches.Add(FName(*FString::Printf(TEXT("%s.%d"), Id, Index)));
		}
		Def.Order = Def.Switches;
		Def.SwitchPositions = Places;
		return Def;
	}

	inline FGameCatalog MakeAbilityCatalog()
	{
		FGameCatalog C = MakeCatalog();
		C.PlayerRadius = 40.0;
		C.Pulse = PulseNumbers();
		C.Dash = DashNumbers();
		C.Guardian = GuardianNumbers();
		C.bHasGuardian = true;
		C.StartZone = TEXT("Marsh");
		C.StartEntry = TEXT("Start");

		FZoneDef Marsh{TEXT("Marsh"), TEXT("Zone.Marsh"), {TEXT("Start"), TEXT("FromCave")}};
		Marsh.Bounds = Box(0.0, 0.0, 2000.0, 1000.0);
		Marsh.EntryPositions = {FVector2D(-1700.0, 0.0), FVector2D(1700.0, 0.0)};
		AddDivider(Marsh.Walls, 0.0);
		AddAlcove(Marsh.Walls, -1000.0, 700.0);

		FZoneDef Cave{TEXT("Cave"), TEXT("Zone.Cave"), {TEXT("FromMarsh"), TEXT("Far")}};
		Cave.Bounds = Box(0.0, 0.0, 2000.0, 1000.0);
		Cave.CeilingHeight = 1400.0;
		Cave.EntryPositions = {FVector2D(-1700.0, 0.0), FVector2D(300.0, 500.0)};
		// The great crack: from wall to wall, 340 cm wide.
		Cave.Cracks = {Box(0.0, 0.0, 170.0, 1000.0)};
		AddAlcove(Cave.Walls, -1000.0, 700.0);
		// A side room behind crystal, closed to the south.
		Cave.Walls.Add(Box(-1710.0, -750.0, 10.0, 250.0));
		Cave.Walls.Add(Box(-1290.0, -750.0, 10.0, 250.0));
		AddDivider(Cave.Walls, 1600.0);
		C.Zones = {Marsh, Cave};

		C.Beacons = {{TEXT("B.Marsh"), TEXT("Marsh"), TEXT("Start")}, {TEXT("B.Far"), TEXT("Cave"), TEXT("Far")}};
		C.Puzzles.Reset();
		FPuzzleDef Blocks = CenizaWorldTest::BlockPuzzle();
		Blocks.Zone = TEXT("Marsh");
		Blocks.Origin = FVector2D(-1900.0, -950.0);
		C.Puzzles.Add(Blocks);
		C.Puzzles.Add(PulsePuzzle(TEXT("P.Torch"), TEXT("Marsh"), EPuzzlePiece::Torch,
			{FVector2D(-400.0, 600.0), FVector2D(-400.0, -600.0), FVector2D(-600.0, 0.0)}));
		C.Puzzles.Add(PulsePuzzle(TEXT("P.Prism"), TEXT("Cave"), EPuzzlePiece::Prism,
			{FVector2D(-500.0, -600.0), FVector2D(-900.0, -600.0), FVector2D(0.0, 0.0)}));

		C.Gates = {Gate(TEXT("G.Shrine"), TEXT("Marsh"), EGateKind::Puzzle, TEXT("P.Blocks"), Box(-1000.0, 450.0, 200.0, 10.0)),
			Gate(TEXT("G.Torches"), TEXT("Marsh"), EGateKind::Puzzle, TEXT("P.Torch"), Box(0.0, 0.0, 20.0, 150.0)),
			Gate(TEXT("G.Prisms"), TEXT("Cave"), EGateKind::Puzzle, TEXT("P.Prism"), Box(-1000.0, 450.0, 200.0, 10.0)),
			Gate(TEXT("G.Crystal"), TEXT("Cave"), EGateKind::Shatter, NAME_None, Box(-1500.0, -500.0, 200.0, 15.0)),
			Gate(TEXT("G.Boss"), TEXT("Cave"), EGateKind::Boss, BossIds::Guardian, Box(1600.0, 0.0, 20.0, 150.0)),
			Gate(TEXT("G.Sealed"), TEXT("Cave"), EGateKind::Sealed, TEXT("World.Sealed"), Box(1800.0, -600.0, 180.0, 10.0))};
		C.Chests = {Chest(TEXT("C.Marsh"), TEXT("Marsh"), -1600.0, 800.0), Chest(TEXT("C.Gem"), TEXT("Cave"), -1500.0, -800.0),
			Chest(TEXT("C.Prize"), TEXT("Cave"), 1850.0, 500.0), Chest(TEXT("C.Never"), TEXT("Cave"), 1800.0, -850.0)};
		// The corner behind the sealed door.
		C.Zones[1].Walls.Add(Box(1620.0 - 10.0, -800.0, 10.0, 200.0));
		C.Shrines = {{TEXT("S.Pulse"), TEXT("Marsh"), AbilityIds::Pulse, FVector2D(-1000.0, 800.0)},
			{TEXT("S.Dash"), TEXT("Cave"), AbilityIds::Dash, FVector2D(-1000.0, 800.0)}};
		FBossRoomDef Room;
		Room.Id = BossIds::Guardian;
		Room.Zone = TEXT("Cave");
		Room.Position = FVector2D(1000.0, 0.0);
		Room.Yaw = UE_DOUBLE_PI;
		Room.Area = Box(900.0, 0.0, 600.0, 800.0);
		C.BossRooms = {Room};
		C.Exits = {Exit(TEXT("X.ToCave"), TEXT("Marsh"), TEXT("Cave"), TEXT("FromMarsh"), Box(1950.0, 0.0, 50.0, 200.0)),
			Exit(TEXT("X.ToMarsh"), TEXT("Cave"), TEXT("Marsh"), TEXT("FromCave"), Box(-1950.0, 0.0, 50.0, 200.0))};
		C.Signs.Reset();
		C.EnemyGroups.Reset();
		return C;
	}

	/** A game with the Blade and, if asked, an ability, standing at the start. */
	inline FProgress Fresh(const FGameCatalog& Catalog)
	{
		FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
		TArray<FName> Opened;
		SetStoryFlag(Progress, Catalog, StoryFlags::BladeTaken, Opened);
		return Progress;
	}

	inline int32 CountEvents(const TArray<FLogicEvent>& Events, ELogicEventType Type)
	{
		int32 Count = 0;
		for (const FLogicEvent& Event : Events)
		{
			Count += Event.Type == Type ? 1 : 0;
		}
		return Count;
	}
} // namespace CenizaAbilityTest
