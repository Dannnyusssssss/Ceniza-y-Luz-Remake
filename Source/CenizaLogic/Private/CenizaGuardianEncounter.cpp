#include "CenizaGuardianEncounter.h"

#include "CenizaCatalog.h"
#include "CenizaGeometry.h"

namespace Ceniza
{
	namespace SummonKinds
	{
		const FName Brumilla(TEXT("Brumilla"));
		const FName Acechador(TEXT("Acechador"));
	} // namespace SummonKinds

	namespace
	{
		/** Spots drawn at random before the room is searched in order. */
		constexpr int32 SpotTries = 24;
		/** The search in order: this many spots along each side of the room. */
		constexpr int32 SpotsPerSide = 9;
	} // namespace

	FBox2D FindBossDoor(const FGameCatalog& Catalog, const FBossRoomDef& Room)
	{
		FBox2D Door(ForceInit);
		if (!IsUsableBox(Room.Area))
		{
			return Door;
		}
		// No farther out than the push that is not yet leaving.
		const double Lowest = Room.Area.Min.X - Catalog.Guardian.LeaveMargin;
		for (const FGateDef& Gate : Catalog.Gates)
		{
			const FBox2D& Area = Gate.Area;
			if (Gate.Zone == Room.Zone && IsUsableBox(Area) && Area.Max.X <= Room.Area.Min.X && Area.Max.X >= Lowest &&
				Area.Max.Y > Room.Area.Min.Y && Area.Min.Y < Room.Area.Max.Y && (!Door.bIsValid || Area.Max.X > Door.Max.X))
			{
				Door = Area;
			}
		}
		return Door;
	}

	void FGuardianEncounter::Setup(
		const FGuardianEncounterParams& InParams, const FBox2D& InRoom, const FBox2D& InDoor, int32 InBossId, uint64 Seed)
	{
		Params = InParams;
		Room = InRoom;
		Door = InDoor;
		BossId = InBossId;
		Rng = FRng(Seed);
		bSealed = false;
		bCalled = false;
		Rearm();
	}

	void FGuardianEncounter::Rearm()
	{
		bStageCalled = false;
		bSecondCalled = false;
	}

	void FGuardianEncounter::Emit(ELogicEventType Type, int64 StepIndex, TArray<FLogicEvent>& Events, float Value) const
	{
		Events.Add({Type, StepIndex, BossId, INDEX_NONE, Value});
	}

	void FGuardianEncounter::Release(int64 StepIndex, TArray<FLogicEvent>& Events, FGuardianEncounterOutput& Out)
	{
		Out.Reset();
		if (bSealed)
		{
			bSealed = false;
			Emit(ELogicEventType::BossSealOpened, StepIndex, Events);
		}
		if (bCalled)
		{
			bCalled = false;
			Out.bDismiss = true;
			Emit(ELogicEventType::BossSummonsDismissed, StepIndex, Events);
		}
	}

	void FGuardianEncounter::Step(const FGuardian& Boss, const FGuardianEncounterInput& In, FIsSummonSpotClear IsClear, int64 StepIndex,
		TArray<FLogicEvent>& Events, FGuardianEncounterOutput& Out)
	{
		Out.Reset();
		const EGuardianPhase Phase = Boss.GetPhase();
		if (Phase == EGuardianPhase::Dormant)
		{
			Release(StepIndex, Events, Out);
			Rearm();
			return;
		}
		if (!In.bPlayerAlive || Phase == EGuardianPhase::Dying || Phase == EGuardianPhase::Defeated || !IsFinitePoint(In.PlayerPos))
		{
			Release(StepIndex, Events, Out);
			return;
		}
		StepSeal(In, StepIndex, Events);

		const int32 Alive = FMath::Max(In.SummonsAlive, 0);
		if (!bStageCalled && Boss.GetStage() >= 2)
		{
			bStageCalled = true;
			CallEnemies(Boss, In, IsClear, StepIndex, Events, Out);
		}
		// Looked at once, when the health first gets there: with something still alive (or just called) there is no second call.
		if (!bSecondCalled && Params.SecondAt > 0.0 && Boss.GetHealthFraction() <= Params.SecondAt + UE_DOUBLE_KINDA_SMALL_NUMBER)
		{
			bSecondCalled = true;
			if (Alive == 0 && Out.Summons.IsEmpty())
			{
				CallEnemies(Boss, In, IsClear, StepIndex, Events, Out);
			}
		}
	}

	void FGuardianEncounter::StepSeal(const FGuardianEncounterInput& In, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		if (!IsUsableBox(Door))
		{
			return;
		}
		if (bSealed)
		{
			// Past the middle of the barrier there is no way to be but outside: never leave anyone locked out.
			if (In.PlayerPos.X < Door.GetCenter().X)
			{
				bSealed = false;
				Emit(ELogicEventType::BossSealOpened, StepIndex, Events);
			}
			return;
		}
		// Never on top of the player, whatever the data says.
		if (Params.CloseX > 0.0 && In.PlayerPos.X > Params.CloseX && In.PlayerPos.X > Door.Max.X && Room.IsInsideOrOn(In.PlayerPos) &&
			!CircleOverlapsBox(In.PlayerPos, In.PlayerRadius, Door))
		{
			bSealed = true;
			Emit(ELogicEventType::BossSealClosed, StepIndex, Events);
		}
	}

	void FGuardianEncounter::CallEnemies(const FGuardian& Boss, const FGuardianEncounterInput& In, FIsSummonSpotClear IsClear,
		int64 StepIndex, TArray<FLogicEvent>& Events, FGuardianEncounterOutput& Out)
	{
		const int32 Free = FMath::Min(Params.MaxActive, MaxGuardianSummons) - FMath::Max(In.SummonsAlive, 0);
		const TPair<FName, int32> Wanted[] = {{SummonKinds::Brumilla, Params.Brumillas}, {SummonKinds::Acechador, Params.Acechadores}};
		for (const TPair<FName, int32>& Kind : Wanted)
		{
			for (int32 Index = 0; Index < Kind.Value && Out.Summons.Num() < Free; ++Index)
			{
				FVector2D Spot;
				if (FindSpot(Boss, In, Kind.Key, IsClear, Out, Spot))
				{
					const FVector2D Toward = In.PlayerPos - Spot;
					Out.Summons.Add({Kind.Key, Spot, FMath::Atan2(Toward.Y, Toward.X), Params.HealthFactor});
				}
			}
		}
		if (!Out.Summons.IsEmpty())
		{
			bCalled = true;
			Emit(ELogicEventType::BossSummoned, StepIndex, Events, static_cast<float>(Out.Summons.Num()));
		}
	}

	bool FGuardianEncounter::FindSpot(const FGuardian& Boss, const FGuardianEncounterInput& In, FName Kind, FIsSummonSpotClear IsClear,
		const FGuardianEncounterOutput& Taken, FVector2D& OutSpot)
	{
		if (!IsUsableBox(Room))
		{
			return false;
		}
		// The same space the spikes leave to the walls, and as much to the boss and between two that appear.
		const double Margin = Boss.GetParams().Spikes.EdgeMargin;
		const FVector2D Half = Room.GetExtent();
		const FVector2D Inset(FMath::Min(Margin, Half.X), FMath::Min(Margin, Half.Y));
		const FVector2D Low = Room.Min + Inset;
		const FVector2D Size = Room.Max - Inset - Low;
		const auto IsFree = [&](const FVector2D& Spot)
		{
			if (FVector2D::Distance(Spot, In.PlayerPos) < Params.MinPlayerDistance ||
				FVector2D::Distance(Spot, Boss.GetPosition()) < Boss.GetParams().Radius + Margin)
			{
				return false;
			}
			for (const FGuardianSummonOrder& Other : Taken.Summons)
			{
				if (FVector2D::Distance(Spot, Other.Position) < Margin * 2.0)
				{
					return false;
				}
			}
			return IsClear(Kind, Spot);
		};
		for (int32 Try = 0; Try < SpotTries; ++Try)
		{
			// Two statements: the order of the draws must not be left to the compiler.
			const double AlongX = Rng.NextFloat();
			const double AlongY = Rng.NextFloat();
			const FVector2D Spot = Low + FVector2D(AlongX * Size.X, AlongY * Size.Y);
			if (IsFree(Spot))
			{
				OutSpot = Spot;
				return true;
			}
		}
		// Unlucky or crowded: the free spot of a grid that is farthest from the player.
		double Best = -1.0;
		for (int32 Column = 0; Column < SpotsPerSide; ++Column)
		{
			for (int32 Line = 0; Line < SpotsPerSide; ++Line)
			{
				const FVector2D Spot = Low + FVector2D(Size.X * Column / (SpotsPerSide - 1), Size.Y * Line / (SpotsPerSide - 1));
				const double Distance = FVector2D::Distance(Spot, In.PlayerPos);
				if (Distance > Best && IsFree(Spot))
				{
					Best = Distance;
					OutSpot = Spot;
				}
			}
		}
		return Best >= 0.0;
	}
} // namespace Ceniza
