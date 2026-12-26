#include "CenizaAbilityRunner.h"
#include "CenizaAbilityTestWorld.h"
#include "CenizaFixedStep.h"
#include "CenizaFlashLimiter.h"
#include "CenizaPlayerMotion.h"
#include "CenizaReach.h"
#include "CenizaSave.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

/* The abilities as the game drives them: one runner per zone, fed step by step. */

namespace
{
	/** A player of one zone: what the game layer holds. */
	struct FPlayer
	{
		FGameCatalog Catalog = MakeAbilityCatalog();
		FProgress Progress;
		FAbilityRunner Runner;
		TArray<FLogicEvent> Events;
		TArray<FPulseHit> Hits;
		TArray<FPulseTarget> Targets;
		int64 Step = 0;
		/** What the engine's sweep answers, at most the distance asked. */
		double Clear = 1.0e9;

		FPlayer() { Progress = Fresh(Catalog); }

		void Learn(FName Ability) { Progress.Abilities.AddUnique(Ability); }

		void Enter(const TCHAR* Zone, const FVector2D& At) { Runner.Enter(Catalog, FName(Zone), Progress, At); }

		FAbilityStart Run(const FAbilityIntent& Intent, const FVector2D& At)
		{
			++Step;
			const FAbilityStart Start = Runner.TryStart(
				Catalog, Progress, Intent, At, Targets,
				[this](const FVector2D&, const FVector2D&, double Distance) { return FMath::Min(Clear, Distance); }, Step, Events);
			Runner.Advance(FixedStepSeconds, Catalog, Targets, Step, Events, Hits);
			return Start;
		}

		void Wait(double Seconds)
		{
			for (int32 Left = FMath::CeilToInt(Seconds * FixedStepHz); Left > 0; --Left)
			{
				++Step;
				Runner.Advance(FixedStepSeconds, Catalog, Targets, Step, Events, Hits);
			}
		}
	};

	FAbilityIntent Fire(double ViewYaw)
	{
		FAbilityIntent Intent;
		Intent.bPulse = true;
		Intent.ViewYaw = ViewYaw;
		Intent.bFree = true;
		return Intent;
	}

	FAbilityIntent Lunge(const FVector2D& Push)
	{
		FAbilityIntent Intent;
		Intent.bDash = true;
		Intent.Push = Push;
		Intent.bFree = true;
		return Intent;
	}

	const FVector2D East(1.0, 0.0);
} // namespace

CENIZA_WORLD_TEST(FRunnerNotLearntTest, "CenizaYLuz.Logic.AbilityRunner.NothingUntilLearnt")
{
	FPlayer Player;
	Player.Enter(TEXT("Marsh"), FVector2D(-1700.0, 0.0));
	FAbilityIntent Both = Fire(0.0);
	Both.bDash = true;
	const FAbilityStart Start = Player.Run(Both, FVector2D(-1700.0, 0.0));
	TestTrue(TEXT("Nothing starts"), !Start.bPulse && !Start.bDash && Player.Events.IsEmpty());

	Player.Learn(AbilityIds::Pulse);
	FAbilityIntent Busy = Fire(0.0);
	Busy.bFree = false;
	TestFalse(TEXT("Not while rolling or pushed"), Player.Run(Busy, FVector2D(-1700.0, 0.0)).bPulse);
	TestTrue(TEXT("Once free"), Player.Run(Fire(0.0), FVector2D(-1700.0, 0.0)).bPulse);
	return true;
}

CENIZA_WORLD_TEST(FRunnerContinueTest, "CenizaYLuz.Logic.AbilityRunner.LearntAtTheAltarAndKeptOnContinue")
{
	FPlayer Player;
	TArray<FName> Opened;
	SolvePuzzle(Player.Progress, Player.Catalog, TEXT("P.Blocks"), Opened);
	TestTrue(TEXT("Learnt"), LearnAbility(Player.Progress, Player.Catalog, AbilityIds::Pulse, Opened));

	const FSaveParseResult Loaded = ParseProgress(SerializeProgress(Player.Progress, Player.Catalog), Player.Catalog);
	TestTrue(TEXT("Loaded clean"), !Loaded.bWasCorrupt && Loaded.RepairedFields == 0);
	Player.Progress = Loaded.Progress;
	Player.Enter(TEXT("Marsh"), FVector2D(-1700.0, 0.0));
	TestTrue(TEXT("The Pulse fires after continuing"), Player.Run(Fire(0.0), FVector2D(-1700.0, 0.0)).bPulse);
	return true;
}

CENIZA_WORLD_TEST(FRunnerTorchesTest, "CenizaYLuz.Logic.AbilityRunner.TorchesLitInOrderByThePulse")
{
	FPlayer Player;
	Player.Learn(AbilityIds::Pulse);
	Player.Enter(TEXT("Marsh"), FVector2D(-1700.0, 0.0));
	const FPuzzleDef& Torches = *Player.Catalog.FindPuzzle(TEXT("P.Torch"));
	for (int32 Index = 0; Index < Torches.Switches.Num(); ++Index)
	{
		Player.Targets.Add({Index, EPulseTargetKind::Torch, Torches.SwitchPositions[Index], PulseNumbers().PieceRadius});
	}
	// Where to stand for each torch, and where to look.
	const FVector2D Stands[] = {FVector2D(-400.0, 300.0), FVector2D(-400.0, -300.0), FVector2D(-900.0, 0.0)};
	const double Views[] = {UE_DOUBLE_HALF_PI, -UE_DOUBLE_HALF_PI, 0.0};

	FPuzzleState State;
	State.Enter(Torches, false);
	const auto Light = [&](int32 Index)
	{
		Player.Wait(2.0);
		Player.Hits.Reset();
		TestTrue(TEXT("Fires"), Player.Run(Fire(Views[Index]), Stands[Index]).bPulse);
		Player.Wait(0.5);
		const bool bReached = Player.Hits.Num() == 1 && Player.Hits[0].TargetId == Index;
		TestTrue(TEXT("Reaches its torch"), bReached);
		return bReached ? State.PressSwitch(Torches, Torches.Switches[Index]) : ESwitchResult::Ignored;
	};
	Light(0);
	Light(2);
	TestEqual(TEXT("Out of order puts them out"), State.GetPressed(), 0);
	Light(0);
	Light(1);
	Light(2);
	TestTrue(TEXT("In order solves it"), State.IsSolved());
	return true;
}

CENIZA_WORLD_TEST(FRunnerDashWallsTest, "CenizaYLuz.Logic.AbilityRunner.DashStopsAtAWallAShutDoorAndTheEdge")
{
	FPlayer Player;
	Player.Learn(AbilityIds::Dash);
	Player.Enter(TEXT("Marsh"), FVector2D(-1700.0, 0.0));
	// The body may come this close to a face at x = -20: its radius less the skin of the Dash.
	const double Near = -20.0 - Player.Catalog.PlayerRadius + DashWallSkin + 0.01;

	const FAbilityStart Wall = Player.Run(Lunge(East), FVector2D(-300.0, 500.0));
	TestTrue(TEXT("Short of the wall"), Wall.bDash && Wall.DashTo.X <= Near);
	Player.Wait(3.0);
	const FAbilityStart Door = Player.Run(Lunge(East), FVector2D(-300.0, 0.0));
	TestTrue(TEXT("Short of the shut door"), Door.bDash && Door.DashTo.X <= Near);
	Player.Wait(3.0);
	const FAbilityStart Edge = Player.Run(Lunge(East), FVector2D(1800.0, 0.0));
	TestTrue(TEXT("Inside the zone"), Edge.bDash && Edge.DashTo.X <= 2000.0 - Player.Catalog.PlayerRadius);

	Player.Wait(3.0);
	TArray<FName> Opened;
	SolvePuzzle(Player.Progress, Player.Catalog, TEXT("P.Torch"), Opened);
	Player.Runner.Refresh(Player.Catalog, Player.Progress);
	const FAbilityStart Through = Player.Run(Lunge(East), FVector2D(-300.0, 0.0));
	TestTrue(TEXT("Through the open door"), Through.bDash && Through.DashTo.X > 300.0);

	Player.Wait(3.0);
	Player.Clear = 200.0;
	const FAbilityStart Rock = Player.Run(Lunge(East), FVector2D(-1700.0, 0.0));
	TestTrue(TEXT("The sweep of the world shortens it"), Rock.bDash && Rock.DashTo.X <= -1499.0 && Rock.DashTo.X > -1600.0);
	return true;
}

CENIZA_WORLD_TEST(FRunnerCrackTest, "CenizaYLuz.Logic.AbilityRunner.CracksShutOnFootCrossedByTheDash")
{
	FPlayer Player;
	const FVector2D Near(-215.0, 0.0);
	Player.Enter(TEXT("Cave"), Near);

	const FVector2D Velocity = Player.Runner.FilterWalk(Near, East * 600.0, FixedStepSeconds);
	TestTrue(TEXT("The walk is held at the edge"), Near.X + Velocity.X * FixedStepSeconds < -170.0 - 30.0);

	const int32 Quarters = Player.Progress.Quarters;
	FVector2D Return;
	TestFalse(TEXT("Safe ground"), Player.Runner.GuardCrack(FVector2D(-400.0, 0.0), FVector2D(-1700.0, 0.0), Return));
	TestTrue(TEXT("Inside it, back"), Player.Runner.GuardCrack(FVector2D(0.0, 0.0), FVector2D(-1700.0, 0.0), Return));
	TestTrue(TEXT("To this side"), Return.X < -170.0);
	TestEqual(TEXT("No life lost"), Player.Progress.Quarters, Quarters);

	Player.Learn(AbilityIds::Dash);
	const FAbilityStart Over = Player.Run(Lunge(East), FVector2D(-300.0, 0.0));
	TestTrue(TEXT("Over it"), Over.bDash && Over.DashTo.X > 170.0);
	TestFalse(TEXT("Not sent back while dashing"), Player.Runner.GuardCrack(FVector2D(0.0, 0.0), FVector2D(-1700.0, 0.0), Return));
	Player.Runner.Interrupt();
	TestFalse(TEXT("A blow cuts it"), Player.Runner.IsDashing());
	TestFalse(TEXT("The wait is kept"), Player.Runner.GetDash().GetCooldown().IsReady());
	TestTrue(TEXT("And then over the crack is sent back"), Player.Runner.GuardCrack(FVector2D(0.0, 0.0), FVector2D(-1700.0, 0.0), Return));
	return true;
}

CENIZA_WORLD_TEST(FRunnerForgedSaveTest, "CenizaYLuz.Logic.AbilityRunner.AForgedGameNeverTrapsNorGivesAbilities")
{
	FPlayer Player;
	const FString Forged = SerializeProgress(Player.Progress, Player.Catalog).Replace(TEXT("abilities=\n"), TEXT("abilities=Dash,Pulse\n"));
	Player.Progress = ParseProgress(Forged, Player.Catalog).Progress;
	TestTrue(TEXT("Abilities no altar could have taught are dropped"), Player.Progress.Abilities.IsEmpty());

	// A game that puts the player inside the crack, with no edge remembered.
	const FVector2D Inside(0.0, 0.0);
	Player.Enter(TEXT("Cave"), Inside);
	TestFalse(TEXT("No Dash"), Player.Run(Lunge(East), Inside).bDash);
	FVector2D Return;
	TestTrue(TEXT("Taken out"), Player.Runner.GuardCrack(Inside, FVector2D(-1700.0, 0.0), Return));
	TestTrue(TEXT("Onto solid ground"), FMath::Abs(Return.X) > 170.0);
	TestFalse(TEXT("And stays"), Player.Runner.GuardCrack(Return, FVector2D(-1700.0, 0.0), Return));
	return true;
}

CENIZA_WORLD_TEST(FRunnerFlashTest, "CenizaYLuz.Logic.AbilityRunner.RepeatedShotsNeverFlashOverThreeASecond")
{
	FPlayer Player;
	// Numbers no data would give: a shot every few steps.
	Player.Catalog.Pulse.Cooldown = 0.05;
	Player.Catalog.Pulse.Range = 200.0;
	Player.Learn(AbilityIds::Pulse);
	Player.Enter(TEXT("Marsh"), FVector2D(-1700.0, 0.0));
	FFlashLimiter Limiter;
	TArray<double> Shown;
	int32 Asked = 0;
	for (int32 Step = 0; Step < 10 * FixedStepHz; ++Step)
	{
		Player.Events.Reset();
		Player.Run(Fire(0.0), FVector2D(-1700.0, 0.0));
		const double Now = Step * FixedStepSeconds;
		for (const FLogicEvent& Event : Player.Events)
		{
			if (Event.Type == ELogicEventType::FlashRequested)
			{
				++Asked;
				if (Limiter.TryAuthorize(Now))
				{
					Shown.Add(Now);
				}
			}
		}
	}
	TestTrue(TEXT("Many were asked for"), Asked > 40);
	TestTrue(TEXT("Some were shown"), !Shown.IsEmpty());
	for (int32 Index = 3; Index < Shown.Num(); ++Index)
	{
		TestTrue(TEXT("At most three in a second"), Shown[Index] - Shown[Index - 3] >= 1.0 - UE_KINDA_SMALL_NUMBER);
	}
	Limiter.SetReduceFlashing(true);
	TestFalse(TEXT("None with reduced flashing"), Limiter.TryAuthorize(100.0));
	return true;
}

CENIZA_WORLD_TEST(FRunnerStopShotTest, "CenizaYLuz.Logic.AbilityRunner.AShotStoppedByTheWorldEndsThere")
{
	FPlayer Player;
	Player.Learn(AbilityIds::Pulse);
	Player.Enter(TEXT("Marsh"), FVector2D(-1700.0, 0.0));
	TestTrue(TEXT("Fires"), Player.Run(Fire(0.0), FVector2D(-1700.0, 0.0)).bPulse);
	const TConstArrayView<FPulseShot> Shots = Player.Runner.GetPulse().GetShots();
	if (!TestEqual(TEXT("One shot"), Shots.Num(), 1))
	{
		return false;
	}
	const int32 Id = Shots[0].Id;
	const FVector2D Rock(-1600.0, 0.0);
	TestTrue(TEXT("Stopped"), Player.Runner.GetMutablePulse().Stop(Id, Rock));
	TestFalse(TEXT("Only once"), Player.Runner.GetMutablePulse().Stop(Id, Rock));
	const TConstArrayView<FPulseEnd> Ended = Player.Runner.GetPulse().GetEnded();
	TestTrue(TEXT("Reported as stopped there"),
		Ended.Num() == 1 && Ended[0].ShotId == Id && Ended[0].bStopped && Ended[0].Position.Equals(Rock));
	Player.Wait(FixedStepSeconds);
	TestTrue(TEXT("Told once"), Player.Runner.GetPulse().GetEnded().IsEmpty());
	return true;
}

CENIZA_WORLD_TEST(FMotionInterruptTest, "CenizaYLuz.Logic.PlayerMotion.AnAbilityDropsTheSwingAndTurnsTheBody")
{
	FPlayerParams Params;
	Params.Movement.WalkSpeed = 200.0;
	Params.Movement.RunSpeed = 500.0;
	Params.Movement.Acceleration = 4000.0;
	Params.Movement.Deceleration = 4000.0;
	Params.Movement.TurnRate = 10.0;
	FPlayerMotion Motion;
	Motion.Reset(0.0);
	TArray<FLogicEvent> Events;
	FPlayerIntent Intent;
	Intent.Move = FVector2D(0.0, 1.0);
	for (int32 Step = 0; Step < 30; ++Step)
	{
		Motion.Step(Intent, 0.0, Params, Step, Events);
	}
	TestFalse(TEXT("Moving"), Motion.GetVelocity().IsNearlyZero());
	Motion.Interrupt(UE_DOUBLE_HALF_PI);
	TestTrue(TEXT("Stopped"), Motion.GetVelocity().IsNearlyZero() && !Motion.GetCombo().IsBusy());
	TestTrue(TEXT("Turned at once"), FMath::IsNearlyEqual(Motion.GetInterpolatedYaw(0.0), UE_DOUBLE_HALF_PI));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
