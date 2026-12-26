#pragma once

#include "CoreMinimal.h"

#include "CenizaObjectives.h"
#include "CenizaReach.h"
#include "CenizaSave.h"
#include "CenizaWorld.h"
#include "Misc/AutomationTest.h"

/** Plays a whole catalog of data by the rules, for the data tests. */
namespace CenizaPlaythroughTest
{
	/**
	 * From a new game, as far as it goes: every chest, puzzle, gate but the sealed ones, ability and boss must be got to, and at
	 * each round the save must come back as it was. Returns the game at the end.
	 */
	inline Ceniza::FProgress PlayAll(FAutomationTestBase& Test, const Ceniza::FGameCatalog& Catalog)
	{
		using namespace Ceniza;
		FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
		int32 Round = 0;
		while (AdvancePlaythrough(Progress, Catalog) && ++Round < 64)
		{
			const FSaveParseResult Loaded = ParseProgress(SerializeProgress(Progress, Catalog), Catalog);
			Test.TestTrue(FString::Printf(TEXT("Round %d: the save round trips"), Round),
				!Loaded.bWasCorrupt && Loaded.RepairedFields == 0 && Loaded.Progress == Progress);
		}
		Test.TestTrue(TEXT("It comes to an end"), Round < 64);
		for (const FChestDef& Chest : Catalog.Chests)
		{
			Test.TestTrue(FString::Printf(TEXT("Chest %s is got to"), *Chest.Id.ToString()), Progress.IsChestOpen(Chest.Id));
		}
		for (const FPuzzleDef& Puzzle : Catalog.Puzzles)
		{
			Test.TestTrue(FString::Printf(TEXT("Puzzle %s is solved"), *Puzzle.Id.ToString()), Progress.IsPuzzleSolved(Puzzle.Id));
		}
		for (const FGateDef& Gate : Catalog.Gates)
		{
			Test.TestEqual(FString::Printf(TEXT("Gate %s opens unless sealed"), *Gate.Id.ToString()), Progress.IsGateOpen(Gate.Id),
				Gate.Kind != EGateKind::Sealed);
		}
		for (const FShrineDef& Shrine : Catalog.Shrines)
		{
			Test.TestTrue(FString::Printf(TEXT("%s is learnt"), *Shrine.Ability.ToString()), Progress.HasAbility(Shrine.Ability));
		}
		for (const FBossRoomDef& Room : Catalog.BossRooms)
		{
			Test.TestTrue(FString::Printf(TEXT("%s is beaten"), *Room.Id.ToString()), Progress.IsBossDefeated(Room.Id));
		}

		FReach Reach;
		FindReach(Catalog, Progress, Reach);
		for (const FZoneDef& Zone : Catalog.Zones)
		{
			for (const FName Entry : Zone.Entries)
			{
				Test.TestTrue(FString::Printf(TEXT("%s of %s can be got to"), *Entry.ToString(), *Zone.Id.ToString()),
					Reach.CanReach({Zone.Id, Entry}));
			}
		}
		for (const FBeaconDef& Beacon : Catalog.Beacons)
		{
			Test.TestTrue(*Beacon.Id.ToString(), RestAtBeacon(Progress, Catalog, Beacon.Id, 1).bRested);
			const FSaveParseResult Loaded = ParseProgress(SerializeProgress(Progress, Catalog), Catalog);
			Test.TestTrue(FString::Printf(TEXT("Saving at %s loads there"), *Beacon.Id.ToString()),
				Loaded.RepairedFields == 0 && Loaded.Progress == Progress);
		}
		return Progress;
	}
} // namespace CenizaPlaythroughTest
