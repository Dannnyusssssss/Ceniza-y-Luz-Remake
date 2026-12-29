#include "CenizaWorld.h"

namespace Ceniza
{
	namespace
	{
		bool HasArrivalPoint(const FGameCatalog& Catalog, const FPlace& Place)
		{
			const FZoneDef* Zone = Catalog.FindZone(Place.Zone);
			return Zone && Zone->Entries.Contains(Place.Entry);
		}
	} // namespace

	bool IsGateRequirementMet(const FProgress& Progress, const FGateDef& Gate)
	{
		switch (Gate.Kind)
		{
			case EGateKind::Flag:
				return Progress.HasFlag(Gate.Target);
			case EGateKind::Puzzle:
				return Progress.IsPuzzleSolved(Gate.Target);
			case EGateKind::Key:
				return Progress.Inventory.Count(Gate.Target) > 0;
			case EGateKind::Boss:
				return Progress.IsBossDefeated(Gate.Target);
			case EGateKind::Shatter:
			case EGateKind::Sealed:
				// Crystal only gives way to the Dash (ShatterGates); a sealed way never opens.
				return false;
		}
		return false;
	}

	void RefreshGates(FProgress& Progress, const FGameCatalog& Catalog, TArray<FName>& OutOpened)
	{
		for (const FGateDef& Gate : Catalog.Gates)
		{
			if (Gate.Kind != EGateKind::Key && !Progress.IsGateOpen(Gate.Id) && IsGateRequirementMet(Progress, Gate))
			{
				Progress.Gates.Add(Gate.Id);
				OutOpened.Add(Gate.Id);
			}
		}
	}

	EGateUse UseGate(FProgress& Progress, const FGameCatalog& Catalog, FName Gate)
	{
		const FGateDef* Def = Catalog.FindGate(Gate);
		if (!Def)
		{
			return EGateUse::Unknown;
		}
		if (Progress.IsGateOpen(Gate))
		{
			return EGateUse::AlreadyOpen;
		}
		if (Def->Kind != EGateKind::Key || !Progress.Inventory.Remove(Def->Target))
		{
			return EGateUse::Locked;
		}
		Progress.Gates.Add(Gate);
		return EGateUse::Opened;
	}

	bool SetStoryFlag(FProgress& Progress, const FGameCatalog& Catalog, FName Flag, TArray<FName>& OutOpened)
	{
		if (!IsStoryFlag(Flag) || Progress.HasFlag(Flag))
		{
			return false;
		}
		Progress.Flags.Add(Flag);
		RefreshGates(Progress, Catalog, OutOpened);
		return true;
	}

	bool SolvePuzzle(FProgress& Progress, const FGameCatalog& Catalog, FName Puzzle, TArray<FName>& OutOpened)
	{
		if (!Catalog.FindPuzzle(Puzzle) || Progress.IsPuzzleSolved(Puzzle))
		{
			return false;
		}
		Progress.Puzzles.Add(Puzzle);
		RefreshGates(Progress, Catalog, OutOpened);
		return true;
	}

	bool LearnAbility(FProgress& Progress, const FGameCatalog& Catalog, FName Ability, TArray<FName>& OutOpened)
	{
		if (!IsAbility(Ability) || Progress.HasAbility(Ability))
		{
			return false;
		}
		Progress.Abilities.Add(Ability);
		RefreshGates(Progress, Catalog, OutOpened);
		return true;
	}

	void ShatterGates(FProgress& Progress, const FGameCatalog& Catalog, TConstArrayView<FName> Broken, TArray<FName>& OutOpened)
	{
		for (const FName Id : Broken)
		{
			const FGateDef* Gate = Catalog.FindGate(Id);
			if (Gate && Gate->Kind == EGateKind::Shatter && !Progress.IsGateOpen(Id))
			{
				Progress.Gates.Add(Id);
				OutOpened.Add(Id);
			}
		}
	}

	bool DefeatBoss(FProgress& Progress, const FGameCatalog& Catalog, FName Boss, TArray<FName>& OutOpened)
	{
		if (!IsBoss(Boss) || Progress.IsBossDefeated(Boss))
		{
			return false;
		}
		Progress.Bosses.Add(Boss);
		RefreshGates(Progress, Catalog, OutOpened);
		return true;
	}

	bool TravelTo(FProgress& Progress, const FGameCatalog& Catalog, const FPlace& Place, bool bHasMap)
	{
		return bHasMap && EnterZone(Progress, Catalog, Place);
	}

	bool LeaveMissingZone(FProgress& Progress, const FGameCatalog& Catalog, TFunctionRef<bool(FName)> HasMap)
	{
		if (HasMap(Progress.Place.Zone))
		{
			return false;
		}
		const FBeaconDef* Beacon = Catalog.FindBeacon(Progress.Beacon);
		Progress.Place =
			Beacon && HasMap(Beacon->Zone) ? FPlace{Beacon->Zone, Beacon->Entry} : FPlace{Catalog.StartZone, Catalog.StartEntry};
		return true;
	}

	bool TouchesExit(const FBox2D& Area, const FVector2D& Position, double BodyRadius)
	{
		return Area.ExpandBy(FMath::Max(BodyRadius, 0.0)).IsInside(Position);
	}

	bool EnterZone(FProgress& Progress, const FGameCatalog& Catalog, const FPlace& Place)
	{
		if (!HasArrivalPoint(Catalog, Place))
		{
			return false;
		}
		Progress.Place = Place;
		return true;
	}

	FRestResult RestAtBeacon(FProgress& Progress, const FGameCatalog& Catalog, FName Beacon, int32 CurrentQuarters)
	{
		FRestResult Result;
		const FBeaconDef* Def = Catalog.FindBeacon(Beacon);
		if (!Def || CurrentQuarters <= 0)
		{
			return Result;
		}
		const int32 Max = MaxQuarters(Progress, Catalog);
		const int32 Before = FMath::Min(CurrentQuarters, Max);
		const int32 Heal = FMath::CeilToInt32(Max * FMath::Clamp(Catalog.Economy.BeaconHealFraction, 0.0, 1.0));
		Progress.Quarters = FMath::Min(Before + Heal, Max);
		Result.bFirstBeacon = Progress.Beacon.IsNone();
		Progress.Beacon = Beacon;
		Progress.Place = {Def->Zone, Def->Entry};
		Result.bRested = true;
		Result.Healed = Progress.Quarters - Before;
		Result.bSave = true;
		Result.bResetEnemies = true;
		return Result;
	}

	FRespawnResult Respawn(FProgress& Progress, const FGameCatalog& Catalog)
	{
		if (const FBeaconDef* Beacon = Catalog.FindBeacon(Progress.Beacon))
		{
			Progress.Place = {Beacon->Zone, Beacon->Entry};
		}
		else if (!HasArrivalPoint(Catalog, Progress.Place))
		{
			Progress.Place = {Catalog.StartZone, Catalog.StartEntry};
		}
		Progress.Quarters = MaxQuarters(Progress, Catalog);
		FRespawnResult Result;
		Result.Place = Progress.Place;
		Result.bResetEnemies = true;
		return Result;
	}

	EDialogueState DialogueStateFor(const FProgress& Progress)
	{
		if (Progress.HasFlag(StoryFlags::GameCompleted))
		{
			return EDialogueState::Finished;
		}
		return Progress.HasFlag(StoryFlags::BladeTaken) ? EDialogueState::After : EDialogueState::Before;
	}

	void DialogueFor(const FProgress& Progress, const FGameCatalog& Catalog, FName Npc, TArray<FSpokenLine>& Out)
	{
		SelectDialogue(Catalog.Dialogues, Npc, DialogueStateFor(Progress), Progress.Character, Out);
	}
} // namespace Ceniza
