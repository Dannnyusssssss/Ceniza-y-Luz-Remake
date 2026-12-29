#include "CenizaAbilityRunner.h"
#include "CenizaFixedStep.h"
#include "CenizaGuardianSiege.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

/* The barrier behind the player: when it shuts and every way it opens. */

CENIZA_WORLD_TEST(FSealLineTest, "CenizaYLuz.Logic.GuardianSeal.ShutsOnlyOnceThePlayerIsPastTheLine")
{
	FSiege Siege;
	Siege.Fight.Player = FVector2D(320.0, 0.0);
	Siege.Run(3.0);
	TestTrue(TEXT("Awake just inside the room"), Siege.Fight.Boss.IsActive());
	TestFalse(TEXT("Not shut before the line"), Siege.Encounter.IsSealed());
	TestFalse(TEXT("Nothing covered"), static_cast<bool>(Siege.Encounter.GetSealArea().bIsValid));
	Siege.Fight.Player = FVector2D(340.0, 0.0);
	Siege.Tick();
	TestFalse(TEXT("Not on the line itself"), Siege.Encounter.IsSealed());
	Siege.Fight.Player = FVector2D(341.0, 0.0);
	Siege.Run(1.0);
	TestTrue(TEXT("Past it, shut"), Siege.Encounter.IsSealed());
	TestEqual(TEXT("Told once"), Siege.Count(ELogicEventType::BossSealClosed), 1);
	TestTrue(TEXT("Over the doorway"), Siege.Encounter.GetSealArea() == SiegeDoor());
	Siege.Fight.Player = FVector2D(320.0, 0.0);
	Siege.Tick();
	TestTrue(TEXT("Backing toward the door does not open it"), Siege.Encounter.IsSealed());
	TestEqual(TEXT("Never opened"), Siege.Count(ELogicEventType::BossSealOpened), 0);
	return true;
}

CENIZA_WORLD_TEST(FSealNotOnPlayerTest, "CenizaYLuz.Logic.GuardianSeal.NeverShutsOnTopOfThePlayer")
{
	// A line set too low: what counts is that the body is clear of the barrier.
	FGuardianEncounterParams Params = SiegeNumbers();
	Params.CloseX = 250.0;
	FSiege Siege(Params);
	Siege.Fight.Player = FVector2D(320.0, 0.0);
	Siege.Run(1.0);
	TestFalse(TEXT("The body still touches the doorway"), Siege.Encounter.IsSealed());
	Siege.Fight.Player = FVector2D(336.0, 0.0);
	Siege.Tick();
	TestTrue(TEXT("Clear of it"), Siege.Encounter.IsSealed());
	return true;
}

CENIZA_WORLD_TEST(FSealFallTest, "CenizaYLuz.Logic.GuardianSeal.FallingInAnyPhaseOpensAndDismisses")
{
	const EGuardianPhase Phases[] = {EGuardianPhase::Awakening, EGuardianPhase::Stalk, EGuardianPhase::Windup, EGuardianPhase::Strike,
		EGuardianPhase::Recover, EGuardianPhase::Shielding, EGuardianPhase::Stagger};
	for (const EGuardianPhase Phase : Phases)
	{
		for (const bool bSecondStage : {false, true})
		{
			const bool bOnlyFirst = Phase == EGuardianPhase::Awakening;
			const bool bOnlySecond = Phase == EGuardianPhase::Shielding || Phase == EGuardianPhase::Stagger;
			if ((bOnlyFirst && bSecondStage) || (bOnlySecond && !bSecondStage))
			{
				continue;
			}
			FSiege Siege;
			bool bThere = false;
			if (Phase == EGuardianPhase::Shielding)
			{
				bThere = Siege.RunUntil(EGuardianPhase::Stalk);
				Siege.HitDownTo(200.0);
			}
			else if (bSecondStage)
			{
				bThere = Siege.ToSecondStage();
				if (Phase == EGuardianPhase::Stagger)
				{
					bThere = bThere && Siege.Fight.BreakArmor();
				}
			}
			else
			{
				bThere = true;
			}
			bThere = bThere && Siege.RunUntil(Phase);
			const FString Where = FString::Printf(TEXT("Phase %d, stage %d"), static_cast<int32>(Phase), bSecondStage ? 2 : 1);
			if (!TestTrue(Where + TEXT(": reached and shut"), bThere && Siege.Encounter.IsSealed()))
			{
				continue;
			}
			const bool bHadCalled = !Siege.Called.IsEmpty();
			Siege.bPlayerAlive = false;
			Siege.Tick();
			TestFalse(Where + TEXT(": open"), Siege.Encounter.IsSealed());
			TestEqual(Where + TEXT(": nothing left"), Siege.Alive, 0);
			TestEqual(Where + TEXT(": dismissed if something was called"), Siege.Dismissals, bHadCalled ? 1 : 0);
			Siege.Run(2.0);
			TestFalse(Where + TEXT(": stays open while down"), Siege.Encounter.IsSealed());
			TestEqual(Where + TEXT(": nothing more is called"), Siege.Alive, 0);
		}
	}
	return true;
}

CENIZA_WORLD_TEST(FSealKillTest, "CenizaYLuz.Logic.GuardianSeal.BeatingItOpensAndTheCalledOnesFade")
{
	FSiege Siege;
	TestTrue(TEXT("Second stage, two called"), Siege.ToSecondStage() && Siege.Alive == 2 && Siege.Encounter.IsSealed());
	TestTrue(TEXT("Beaten with them alive"), Siege.BreakAndHitDownTo(0.0));
	TestTrue(TEXT("Fading"), Siege.Fight.Boss.GetPhase() == EGuardianPhase::Dying);
	TestFalse(TEXT("Open at once, not when it is gone"), Siege.Encounter.IsSealed());
	TestEqual(TEXT("Dismissed"), Siege.Dismissals, 1);
	TestEqual(TEXT("Told"), Siege.Count(ELogicEventType::BossSummonsDismissed), 1);
	TestTrue(TEXT("Then it is gone"), Siege.RunUntil(EGuardianPhase::Defeated));
	Siege.Run(3.0);
	TestFalse(TEXT("Still open"), Siege.Encounter.IsSealed());
	TestEqual(TEXT("Nothing else is called"), Siege.Called.Num(), 2);
	return true;
}

CENIZA_WORLD_TEST(FSealLeaveTest, "CenizaYLuz.Logic.GuardianSeal.ThePlayerIsNeverShutOutWithTheBossAwake")
{
	// Just past the barrier but within the margin that is not yet leaving: the boss stays awake, the way is open.
	FSiege Siege;
	TestTrue(TEXT("Shut"), Siege.RunUntil(EGuardianPhase::Stalk) && Siege.Encounter.IsSealed());
	Siege.Fight.Player = FVector2D(200.0, 0.0);
	Siege.Tick();
	TestTrue(TEXT("Still awake"), Siege.Fight.Boss.IsActive());
	TestFalse(TEXT("But never locked out"), Siege.Encounter.IsSealed());

	// Gone for good (a journey, a moved player): asleep, open, dismissed, and a new fight calls again.
	FSiege Gone;
	TestTrue(TEXT("Second stage"), Gone.ToSecondStage() && Gone.Alive == 2);
	Gone.Fight.Player = FVector2D(-600.0, 0.0);
	Gone.Tick();
	TestTrue(TEXT("Asleep"), Gone.Fight.Boss.GetPhase() == EGuardianPhase::Dormant);
	TestTrue(TEXT("Open and dismissed"), !Gone.Encounter.IsSealed() && Gone.Dismissals == 1 && Gone.Alive == 0);
	Gone.Fight.Player = FVector2D(500.0, 0.0);
	TestTrue(TEXT("Back in: shut again and calls again"), Gone.ToSecondStage() && Gone.Encounter.IsSealed() && Gone.Alive == 2);
	return true;
}

CENIZA_WORLD_TEST(FSealReleaseTest, "CenizaYLuz.Logic.GuardianSeal.AnyOtherExitOpensItOnce")
{
	// Going to the menu, a journey or the map unloading: the game layer releases the fight.
	FSiege Siege;
	TestTrue(TEXT("Second stage"), Siege.ToSecondStage() && Siege.Encounter.IsSealed());
	Siege.Encounter.Release(Siege.Fight.Step, Siege.Fight.Events, Siege.Out);
	TestTrue(TEXT("Open, and dismiss"), !Siege.Encounter.IsSealed() && Siege.Out.bDismiss && Siege.Out.Summons.IsEmpty());
	Siege.Encounter.Release(Siege.Fight.Step, Siege.Fight.Events, Siege.Out);
	TestFalse(TEXT("Nothing the second time"), Siege.Out.bDismiss);
	TestEqual(TEXT("One opening"), Siege.Count(ELogicEventType::BossSealOpened), 1);
	TestEqual(TEXT("One dismissal"), Siege.Count(ELogicEventType::BossSummonsDismissed), 1);
	return true;
}

CENIZA_WORLD_TEST(FSealReloadTest, "CenizaYLuz.Logic.GuardianSeal.LoadingTheGameAgainStartsOpen")
{
	FSiege Before;
	TestTrue(TEXT("Mid fight"), Before.ToSecondStage() && Before.Encounter.IsSealed());
	// Loading the game builds the fight anew: nothing of it was saved.
	FSiege After;
	TestFalse(TEXT("Open"), After.Encounter.IsSealed());
	After.Fight.Player = FVector2D(0.0, 0.0);
	After.Run(2.0);
	TestTrue(TEXT("Outside: asleep, open, nothing called"),
		After.Fight.Boss.GetPhase() == EGuardianPhase::Dormant && !After.Encounter.IsSealed() && After.Called.IsEmpty());
	After.Fight.Player = FVector2D(500.0, 0.0);
	TestTrue(TEXT("The new fight is whole and calls again"), After.ToSecondStage() && After.Called.Num() == 2);

	// A saved game with the boss beaten never shuts anything.
	FSiege Beaten;
	const FGameCatalog Catalog = MakeAbilityCatalog();
	Beaten.Fight.Boss.Setup(Catalog.Guardian, Catalog.BossRooms[0], true, BossId);
	Beaten.Run(5.0);
	TestTrue(TEXT("Open for good"), !Beaten.Encounter.IsSealed() && Beaten.Called.IsEmpty() && Beaten.Fight.Events.IsEmpty());
	return true;
}

CENIZA_WORLD_TEST(FSealSolidTest, "CenizaYLuz.Logic.GuardianSeal.StopsTheDashAndThePulseWhileShut")
{
	const FGameCatalog Catalog = MakeAbilityCatalog();
	FProgress Progress = Fresh(Catalog);
	Progress.Abilities = {AbilityIds::Pulse, AbilityIds::Dash};
	FAbilityRunner Runner;
	const FVector2D Start(1000.0, 0.0);
	Runner.Enter(Catalog, TEXT("Cave"), Progress, Start);
	const int32 Solids = Runner.GetObstacles().Solids.Num();
	const FBox2D Seal = Box(800.0, 0.0, 40.0, 300.0);

	Runner.SetSeal(Seal);
	Runner.SetSeal(Seal);
	TestEqual(TEXT("Added once"), Runner.GetObstacles().Solids.Num(), Solids + 1);
	Runner.Refresh(Catalog, Progress);
	TestEqual(TEXT("Kept when the gates change"), Runner.GetObstacles().Solids.Num(), Solids + 1);

	TArray<FLogicEvent> Events;
	FAbilityIntent Back;
	Back.bDash = true;
	Back.bPulse = true;
	Back.bFree = true;
	Back.Push = FVector2D(-1.0, 0.0);
	Back.ViewYaw = UE_DOUBLE_PI;
	const auto Sweep = [](const FVector2D&, const FVector2D&, double Distance) { return Distance; };
	const FAbilityStart Stopped = Runner.TryStart(Catalog, Progress, Back, Start, {}, Sweep, 1, Events);
	TestTrue(
		TEXT("The Dash stops short of it and breaks nothing"), Stopped.bDash && Stopped.DashTo.X >= Seal.Max.X && Stopped.Broken.IsEmpty());
	TArray<FPulseHit> Hits;
	double Lowest = Start.X;
	for (int32 Index = 0; Index < 120; ++Index)
	{
		Runner.Advance(FixedStepSeconds, Catalog, {}, 2 + Index, Events, Hits);
		for (const FPulseShot& Shot : Runner.GetPulse().GetShots())
		{
			Lowest = FMath::Min(Lowest, Shot.Position.X);
		}
	}
	TestTrue(TEXT("Nor does the shot go through"), Lowest >= Seal.GetCenter().X);

	Runner.SetSeal(FBox2D(ForceInit));
	TestEqual(TEXT("Gone when it opens"), Runner.GetObstacles().Solids.Num(), Solids);
	Runner.Reset(Start);
	const FAbilityStart Free = Runner.TryStart(Catalog, Progress, Back, Start, {}, Sweep, 200, Events);
	TestTrue(TEXT("And the way is clear"), Free.bDash && Free.DashTo.X < Seal.Min.X);
	return true;
}

CENIZA_WORLD_TEST(FSealDoorTest, "CenizaYLuz.Logic.GuardianSeal.FindsTheDoorwayBeforeTheRoom")
{
	FGameCatalog Catalog = MakeAbilityCatalog();
	const FBossRoomDef Room = Catalog.BossRooms[0];
	TestFalse(TEXT("None in the test cave"), static_cast<bool>(FindBossDoor(Catalog, Room).bIsValid));
	// Farther out than the margin, in another zone, and the right one.
	Catalog.Gates.Add(Gate(TEXT("G.Far"), TEXT("Cave"), EGateKind::Shatter, NAME_None, Box(0.0, 0.0, 40.0, 300.0)));
	Catalog.Gates.Add(Gate(TEXT("G.Other"), TEXT("Marsh"), EGateKind::Shatter, NAME_None, Box(280.0, 0.0, 10.0, 300.0)));
	TestFalse(TEXT("Still none"), static_cast<bool>(FindBossDoor(Catalog, Room).bIsValid));
	Catalog.Gates.Add(Gate(TEXT("G.Door"), TEXT("Cave"), EGateKind::Shatter, NAME_None, SiegeDoor()));
	TestTrue(TEXT("The one at the way in"), FindBossDoor(Catalog, Room) == SiegeDoor());
	return true;
}

CENIZA_WORLD_TEST(FSealNumbersTest, "CenizaYLuz.Logic.GuardianSeal.NumbersAreCheckedAndOffByDefault")
{
	TArray<FString> Errors;
	TestTrue(TEXT("The test numbers"), ValidateGuardianEncounter(SiegeNumbers(), Errors));
	TestTrue(TEXT("All off is valid"), ValidateGuardianEncounter(FGuardianEncounterParams(), Errors));
	FGuardianEncounterParams Bad = SiegeNumbers();
	Bad.CloseX = std::numeric_limits<double>::quiet_NaN();
	Bad.SecondAt = -0.1;
	Bad.HealthFactor = 0.0;
	Bad.Brumillas = -1;
	Bad.Acechadores = MaxGuardianSummons + 1;
	Bad.MaxActive = 100;
	Bad.MinPlayerDistance = std::numeric_limits<double>::infinity();
	TestFalse(TEXT("Nonsense"), ValidateGuardianEncounter(Bad, Errors));
	TestEqual(TEXT("One per number"), Errors.Num(), 7);

	// Off: the fight as before.
	FSiege Siege{FGuardianEncounterParams()};
	TestTrue(TEXT("Second stage"), Siege.ToSecondStage());
	Siege.BreakAndHitDownTo(100.0);
	TestTrue(TEXT("Never shut, nothing called"), !Siege.Encounter.IsSealed() && Siege.Called.IsEmpty());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
