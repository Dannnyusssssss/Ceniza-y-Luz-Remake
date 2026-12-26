#include "CenizaSaveRepair.h"

#include "CenizaProgress.h"
#include "CenizaReach.h"

namespace Ceniza
{
	namespace
	{
		/** False for a gate noted as open that nothing could have opened. */
		bool CouldBeOpen(const FProgress& Progress, const FGameCatalog& Catalog, FName Id)
		{
			const FGateDef* Gate = Catalog.FindGate(Id);
			if (!Gate)
			{
				return false;
			}
			switch (Gate->Kind)
			{
				case EGateKind::Flag:
					return Progress.HasFlag(Gate->Target);
				case EGateKind::Puzzle:
					return Progress.IsPuzzleSolved(Gate->Target);
				case EGateKind::Boss:
					return Progress.IsBossDefeated(Gate->Target);
				case EGateKind::Shatter:
					return Progress.HasAbility(AbilityIds::Dash);
				case EGateKind::Sealed:
					return false;
				case EGateKind::Key:
					// The key was used up: there is nothing left to check against.
					return true;
			}
			return false;
		}

		/** What can be told from the lists alone. */
		int32 RepairLists(FProgress& Progress, const FGameCatalog& Catalog)
		{
			int32 Removed = Progress.Gates.RemoveAll([&Progress, &Catalog](FName Id) { return !CouldBeOpen(Progress, Catalog, Id); });
			// Torches and prisms only light with the Pulse.
			Removed += Progress.Puzzles.RemoveAll(
				[&Progress, &Catalog](FName Id)
				{
					const FPuzzleDef* Puzzle = Catalog.FindPuzzle(Id);
					return Puzzle && Puzzle->NeedsPulse() && !Progress.HasAbility(AbilityIds::Pulse);
				});
			// The armour of a boss only breaks with the Dash.
			Removed += Progress.Bosses.RemoveAll([&Progress](FName) { return !Progress.HasAbility(AbilityIds::Dash); });
			return Removed;
		}

		/** An ability needs a shrine the player could get to before knowing it. */
		int32 RepairAbilities(FProgress& Progress, const FGameCatalog& Catalog)
		{
			for (int32 Index = Progress.Abilities.Num() - 1; Index >= 0; --Index)
			{
				const FName Ability = Progress.Abilities[Index];
				FProgress Before = Progress;
				Before.Abilities.RemoveAt(Index);
				FReach Reach;
				FindReach(Catalog, Before, Reach);
				const bool bTaught = Reach.Shrines.ContainsByPredicate(
					[&Catalog, Ability](FName Id)
					{
						const FShrineDef* Shrine = Catalog.FindShrine(Id);
						return Shrine && Shrine->Ability == Ability;
					});
				if (!bTaught)
				{
					Progress.Abilities.RemoveAt(Index);
					return 1;
				}
			}
			return 0;
		}

		/** A beaten boss needs a room the player could get to. */
		int32 RepairBosses(FProgress& Progress, const FReach& Reach)
		{
			return Progress.Bosses.RemoveAll([&Reach](FName Boss) { return !Reach.BossRooms.Contains(Boss); });
		}

		int32 RepairPlace(FProgress& Progress, const FGameCatalog& Catalog, const FReach& Reach)
		{
			// Only a zone with a shape says where one can get to in it.
			const auto IsOut = [&Catalog, &Reach](const FPlace& Place)
			{
				const FZoneDef* Zone = Catalog.FindZone(Place.Zone);
				return Zone && Zone->HasShape() && !Reach.CanReach(Place);
			};
			int32 Changed = 0;
			const FBeaconDef* Beacon = Catalog.FindBeacon(Progress.Beacon);
			if (Beacon && IsOut({Beacon->Zone, Beacon->Entry}))
			{
				Progress.Beacon = NAME_None;
				Beacon = nullptr;
				++Changed;
			}
			if (!IsOut(Progress.Place))
			{
				return Changed;
			}
			// The last beacon; else where this zone is come into; else the start of the adventure.
			const FZoneDef* Zone = Catalog.FindZone(Progress.Place.Zone);
			if (Beacon)
			{
				Progress.Place = {Beacon->Zone, Beacon->Entry};
			}
			else if (Zone && !Zone->Entries.IsEmpty() && !IsOut({Zone->Id, Zone->Entries[0]}))
			{
				Progress.Place = {Zone->Id, Zone->Entries[0]};
			}
			else
			{
				Progress.Place = {Catalog.StartZone, Catalog.StartEntry};
			}
			return Changed + 1;
		}
	} // namespace

	int32 RepairProgress(FProgress& Progress, const FGameCatalog& Catalog)
	{
		int32 Changed = 0;
		FReach Reach;
		// Taking one thing out can leave another without ground: until nothing changes.
		for (;;)
		{
			int32 Pass = RepairLists(Progress, Catalog);
			if (Pass == 0)
			{
				Pass = RepairAbilities(Progress, Catalog);
			}
			if (Pass == 0)
			{
				FindReach(Catalog, Progress, Reach);
				Pass = RepairBosses(Progress, Reach);
			}
			if (Pass == 0)
			{
				break;
			}
			Changed += Pass;
		}
		return Changed + RepairPlace(Progress, Catalog, Reach);
	}
} // namespace Ceniza
