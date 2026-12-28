#include "CenizaGuardianTestFight.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

CENIZA_WORLD_TEST(FGuardianWakeTest, "CenizaYLuz.Logic.Guardian.SleepsUntilThePlayerComesIn")
{
	FFight Fight;
	Fight.Player = FVector2D(0.0, 0.0);
	Fight.Run(3.0);
	TestTrue(TEXT("Outside the room it sleeps"), Fight.Boss.GetPhase() == EGuardianPhase::Dormant && !Fight.Boss.IsActive());
	TestEqual(TEXT("And cannot be hit"), Fight.Hit(50.0), 0.0);
	Fight.Player = FVector2D(500.0, 0.0);
	Fight.Tick();
	TestTrue(TEXT("Wakes"), Fight.Boss.GetPhase() == EGuardianPhase::Awakening && Fight.Boss.IsActive());
	TestEqual(TEXT("Once"), Fight.Count(ELogicEventType::BossAwake), 1);
	TestFalse(TEXT("Not hittable while waking"), Fight.Boss.IsHittable());
	Fight.Run(1.8);
	TestTrue(TEXT("Then it stalks"), Fight.Boss.GetPhase() == EGuardianPhase::Stalk);
	TestEqual(TEXT("Whole"), Fight.Boss.GetHealthFraction(), 1.0);
	return true;
}

CENIZA_WORLD_TEST(FGuardianPatternTest, "CenizaYLuz.Logic.Guardian.FirstStageRepeatsItsPattern")
{
	FFight Fight;
	const EGuardianAttack Expected[] = {EGuardianAttack::Sweep, EGuardianAttack::Sweep, EGuardianAttack::Spikes, EGuardianAttack::Sweep,
		EGuardianAttack::Sweep, EGuardianAttack::Spikes};
	for (const EGuardianAttack Attack : Expected)
	{
		if (!Fight.RunUntil(EGuardianPhase::Windup))
		{
			AddError(TEXT("No attack"));
			return false;
		}
		TestEqual(TEXT("In order"), static_cast<int32>(Fight.Boss.GetAttack()), static_cast<int32>(Attack));
		Fight.RunUntil(EGuardianPhase::Recover);
		Fight.RunUntil(EGuardianPhase::Stalk);
	}
	TestEqual(TEXT("Six warnings"), Fight.Count(ELogicEventType::BossWindup), 6);
	TestEqual(TEXT("Six attacks"), Fight.Count(ELogicEventType::BossAttack), 6);
	return true;
}

CENIZA_WORLD_TEST(FGuardianSweepTest, "CenizaYLuz.Logic.Guardian.SweepWarnsStrikesOnceAndTurnsOnlyAtFirst")
{
	FFight Fight;
	TestTrue(TEXT("Warns"), Fight.RunUntil(EGuardianPhase::Windup));
	TestEqual(TEXT("No harm yet"), Fight.Strikes, 0);
	TestEqual(TEXT("Warning just begun"), Fight.Boss.GetWindupProgress(), 0.0);
	Fight.Run(0.575);
	TestEqual(TEXT("Half warned"), Fight.Boss.GetWindupProgress(), 0.5, 0.02);
	Fight.Run(0.3);
	const double Yaw = Fight.Boss.GetYaw();
	// Past the share in which it still turns: moving behind it dodges.
	Fight.Player = Fight.Boss.GetPosition() - FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw)) * 300.0;
	Fight.Run(0.2);
	TestEqual(TEXT("Does not turn any more"), Fight.Boss.GetYaw(), Yaw, 1.0e-9);
	Fight.RunUntil(EGuardianPhase::Recover);
	TestEqual(TEXT("Missed"), Fight.Strikes, 0);
	TestTrue(TEXT("Waits to be answered"), Fight.Boss.IsHittable());
	Fight.RunUntil(EGuardianPhase::Windup);
	Fight.Run(2.0);
	TestEqual(TEXT("A player standing still takes one blow, once"), Fight.Strikes, 1);
	TestEqual(TEXT("Its damage"), Fight.Out.Strike.Damage, 0.0);
	return true;
}

CENIZA_WORLD_TEST(FGuardianSpikesTest, "CenizaYLuz.Logic.Guardian.SpikesMarkTheGroundInsideTheRoom")
{
	// Its usual pattern: nowhere in this small room counts as far away.
	FGameCatalog Catalog = MakeAbilityCatalog();
	Catalog.Guardian.FarDistance = 5000.0;
	FFight Fight;
	Fight.Boss.Setup(Catalog.Guardian, Catalog.BossRooms[0], false, BossId);
	// In a corner of the room, so the spikes around would fall outside it.
	Fight.Player = FVector2D(1490.0, 790.0);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Fight.RunUntil(EGuardianPhase::Windup);
		if (Index < 2)
		{
			Fight.RunUntil(EGuardianPhase::Stalk);
		}
	}
	const TConstArrayView<FVector2D> Spikes = Fight.Boss.GetSpikes();
	TestEqual(TEXT("Four"), Spikes.Num(), 4);
	if (Spikes.Num() != 4)
	{
		return false;
	}
	TestTrue(TEXT("The first under the player"), Spikes[0].Equals(Fight.Player));
	for (int32 Index = 1; Index < 4; ++Index)
	{
		TestTrue(TEXT("Away from the walls"), Spikes[Index].X <= 1400.0 && Spikes[Index].Y <= 700.0);
	}
	const int32 Before = Fight.Strikes;
	Fight.RunUntil(EGuardianPhase::Recover);
	TestEqual(TEXT("Stayed on the mark: hit"), Fight.Strikes, Before + 1);
	Fight.RunUntil(EGuardianPhase::Stalk);
	TestEqual(TEXT("Marks gone"), Fight.Boss.GetSpikes().Num(), 0);
	return true;
}

CENIZA_WORLD_TEST(FGuardianStageTest, "CenizaYLuz.Logic.Guardian.SecondStageAtHalfHealth")
{
	FFight Fight;
	Fight.RunUntil(EGuardianPhase::Stalk);
	Fight.Hit(209.0);
	TestEqual(TEXT("Still the first"), Fight.Boss.GetStage(), 1);
	Fight.Hit(1.0);
	TestEqual(TEXT("The second"), Fight.Boss.GetStage(), 2);
	TestTrue(TEXT("Covering itself"), Fight.Boss.GetPhase() == EGuardianPhase::Shielding && Fight.Boss.IsArmored());
	TestFalse(TEXT("Cannot be hit meanwhile"), Fight.Boss.IsHittable());
	TestEqual(TEXT("Told once"), Fight.Count(ELogicEventType::BossStage), 1);
	Fight.RunUntil(EGuardianPhase::Windup);
	TestEqual(TEXT("Starts with shards"), static_cast<int32>(Fight.Boss.GetAttack()), static_cast<int32>(EGuardianAttack::Shards));
	Fight.RunUntil(EGuardianPhase::Recover);
	TestEqual(TEXT("A fan of five"), Fight.Shards, 5);
	return true;
}

namespace
{
	/** From the start of a wait to the next warning, with the player where it is. */
	double SecondsUntilWarning(FFight& Fight)
	{
		int32 Ticks = 0;
		while (Fight.Boss.GetPhase() == EGuardianPhase::Stalk && Ticks < 6000)
		{
			Fight.Tick();
			++Ticks;
		}
		return Ticks * TestDt;
	}
} // namespace

CENIZA_WORLD_TEST(FGuardianStagePauseTest, "CenizaYLuz.Logic.Guardian.TheSecondStageWaitsLessBetweenAttacks")
{
	FFight Fight;
	const FGuardianParams Params = GuardianNumbers();
	TestTrue(TEXT("First wait"), Fight.RunUntil(EGuardianPhase::Stalk));
	// Within reach of every attack, so only the wait counts.
	Fight.Player = Fight.Boss.GetPosition() - FVector2D(200.0, 0.0);
	TestEqual(TEXT("First stage, as before"), SecondsUntilWarning(Fight), Params.Stalk, 2.0 * TestDt);
	TestTrue(TEXT("Second stage"), Fight.ToSecondStage());
	Fight.Player = Fight.Boss.GetPosition() - FVector2D(200.0, 0.0);
	TestEqual(TEXT("Second stage, sooner"), SecondsUntilWarning(Fight), Params.Stage2Stalk, 2.0 * TestDt);
	return true;
}

CENIZA_WORLD_TEST(FGuardianStageCapTest, "CenizaYLuz.Logic.Guardian.OutOfReachEachStageCapsItsOwnWait")
{
	FGameCatalog Catalog = MakeAbilityCatalog();
	FGuardianParams& Params = Catalog.Guardian;
	// It cannot get close: only the longest wait ends it.
	Params.Speed = 0.0;
	Params.SweepApproach = 1.0;
	Params.RangedApproach = 1.0;
	FFight Fight;
	Fight.Boss.Setup(Params, Catalog.BossRooms[0], false, BossId);
	TestTrue(TEXT("First wait"), Fight.RunUntil(EGuardianPhase::Stalk));
	TestEqual(TEXT("First stage"), SecondsUntilWarning(Fight), Params.Stalk * Params.StalkMaxFactor, 2.0 * TestDt);
	TestTrue(TEXT("Second stage"), Fight.ToSecondStage());
	TestEqual(TEXT("Second stage"), SecondsUntilWarning(Fight), Params.Stage2Stalk * Params.StalkMaxFactor, 2.0 * TestDt);
	return true;
}

CENIZA_WORLD_TEST(FGuardianStagePauseRangeTest, "CenizaYLuz.Logic.Guardian.ABadSecondStageWaitIsRefused")
{
	TArray<FString> Errors;
	FGuardianParams Params = GuardianNumbers();
	for (const double Good : {0.0, 0.9, 60.0})
	{
		Params.Stage2Stalk = Good;
		TestTrue(FString::Printf(TEXT("%g is accepted"), Good), ValidateGuardian(Params, Errors));
	}
	for (const double Bad : {-0.1, 60.1, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(),
			 -std::numeric_limits<double>::infinity()})
	{
		Params.Stage2Stalk = Bad;
		Errors.Reset();
		TestFalse(FString::Printf(TEXT("%g is refused"), Bad), ValidateGuardian(Params, Errors));
		TestTrue(TEXT("And named"), Errors.Num() == 1 && Errors[0].Contains(TEXT("stage2Stalk")));
	}
	return true;
}

CENIZA_WORLD_TEST(FGuardianArmorTest, "CenizaYLuz.Logic.Guardian.OnlyTheDashBreaksTheArmour")
{
	FFight Fight;
	TestTrue(TEXT("Second stage"), Fight.ToSecondStage());
	const double Health = Fight.Boss.GetHealth();
	TestEqual(TEXT("Blocked"), Fight.Hit(50.0), 0.0);
	TestEqual(TEXT("And told"), Fight.Count(ELogicEventType::BossBlocked), 1);
	const FVector2D At = Fight.Boss.GetPosition();
	TestFalse(TEXT("A Dash far away does nothing"),
		Fight.Boss.NotifyDash(At + FVector2D(-300.0, 221.0), At + FVector2D(300.0, 221.0), Fight.Step, Fight.Events));
	TestTrue(TEXT("Passing close breaks it"), Fight.BreakArmor());
	TestTrue(TEXT("Staggered"), Fight.Boss.GetPhase() == EGuardianPhase::Stagger && !Fight.Boss.IsArmored());
	TestFalse(TEXT("Once"), Fight.BreakArmor());
	TestEqual(TEXT("Half as much again"), Fight.Hit(50.0), 75.0);
	TestEqual(TEXT("Health"), Fight.Boss.GetHealth(), Health - 75.0);
	TestEqual(TEXT("Time left"), Fight.Boss.GetArmorDownLeft(), 10.0, 1.0e-6);
	return true;
}

CENIZA_WORLD_TEST(FGuardianArmorBackTest, "CenizaYLuz.Logic.Guardian.CoversItselfAgain")
{
	FFight Fight;
	Fight.ToSecondStage();
	Fight.BreakArmor();
	Fight.Run(3.2);
	TestTrue(TEXT("Recovers from the stagger"), Fight.Boss.GetPhase() != EGuardianPhase::Stagger && !Fight.Boss.IsArmored());
	Fight.Run(9.5);
	TestFalse(TEXT("The stagger does not count"), Fight.Boss.IsArmored());
	Fight.Run(1.0);
	TestTrue(TEXT("Armoured again"), Fight.Boss.IsArmored());
	TestEqual(TEXT("Told"), Fight.Count(ELogicEventType::BossArmorBack), 1);
	return true;
}

CENIZA_WORLD_TEST(FGuardianHitOnceTest, "CenizaYLuz.Logic.Guardian.EachSwingCountsOnce")
{
	FFight Fight;
	Fight.RunUntil(EGuardianPhase::Stalk);
	TestEqual(TEXT("First"), Fight.Boss.ReceiveHit(7, 20.0, Fight.Rng, 0, Fight.Events), 20.0);
	TestEqual(TEXT("Same swing"), Fight.Boss.ReceiveHit(7, 20.0, Fight.Rng, 1, Fight.Events), 0.0);
	TestEqual(TEXT("A shot"), Fight.Boss.ReceiveHit(-1, 14.0, Fight.Rng, 2, Fight.Events), 14.0);
	TestEqual(TEXT("Not a number"), Fight.Boss.ReceiveHit(8, std::numeric_limits<double>::quiet_NaN(), Fight.Rng, 3, Fight.Events), 0.0);
	TestEqual(TEXT("Negative"), Fight.Boss.ReceiveHit(9, -100.0, Fight.Rng, 3, Fight.Events), 0.0);
	TestEqual(TEXT("Health"), Fight.Boss.GetHealth(), 386.0);
	return true;
}

CENIZA_WORLD_TEST(FGuardianDefeatTest, "CenizaYLuz.Logic.Guardian.FadesAwayAndLeavesSparks")
{
	FFight Fight;
	Fight.ToSecondStage();
	Fight.BreakArmor();
	TestEqual(TEXT("No more than it has"), Fight.Hit(10000.0), 200.0);
	TestTrue(TEXT("Dying"), Fight.Boss.GetPhase() == EGuardianPhase::Dying);
	TestEqual(TEXT("Once"), Fight.Count(ELogicEventType::EntityDefeated), 1);
	int32 Sparks = 0;
	for (const FLogicEvent& Event : Fight.Events)
	{
		Sparks += Event.Type == ELogicEventType::SparksDropped ? static_cast<int32>(Event.Value) : 0;
	}
	TestTrue(TEXT("Between 40 and 60"), Sparks >= 40 && Sparks <= 60);
	Fight.Boss.Reset();
	TestTrue(TEXT("A reset does not bring it back"), Fight.Boss.GetPhase() == EGuardianPhase::Dying);
	Fight.Run(1.3);
	TestEqual(TEXT("Half faded"), Fight.Boss.GetDissolveProgress(), 0.5, 0.02);
	Fight.Run(1.4);
	TestTrue(TEXT("Gone"), Fight.Boss.GetPhase() == EGuardianPhase::Defeated && !Fight.Boss.IsActive());
	TestEqual(TEXT("Told once"), Fight.Count(ELogicEventType::BossDefeated), 1);
	Fight.Run(5.0);
	TestEqual(TEXT("Stays gone"), Fight.Count(ELogicEventType::BossDefeated), 1);
	return true;
}

CENIZA_WORLD_TEST(FGuardianLeaveTest, "CenizaYLuz.Logic.Guardian.LeavingTheRoomSendsItBack")
{
	FFight Fight;
	const FVector2D Home = Fight.Boss.GetPosition();
	Fight.ToSecondStage();
	Fight.Run(1.0);
	Fight.Player = FVector2D(0.0, 0.0);
	Fight.Tick();
	TestTrue(TEXT("Asleep"), Fight.Boss.GetPhase() == EGuardianPhase::Dormant);
	TestTrue(TEXT("At its place"), Fight.Boss.GetPosition() == Home);
	TestTrue(TEXT("Whole, first stage, no armour"),
		Fight.Boss.GetHealthFraction() == 1.0 && Fight.Boss.GetStage() == 1 && !Fight.Boss.IsArmored());
	TestEqual(TEXT("Told"), Fight.Count(ELogicEventType::BossReset), 1);
	return true;
}

CENIZA_WORLD_TEST(FGuardianThresholdTest, "CenizaYLuz.Logic.Guardian.AStepOverTheThresholdIsNotLeaving")
{
	FFight Fight;
	Fight.ToSecondStage();
	const double Health = Fight.Boss.GetHealth();
	// The room starts at X = 300.
	const double Margin = Fight.Boss.GetParams().LeaveMargin;
	Fight.Player = FVector2D(300.0 - Margin + 1.0, 0.0);
	Fight.Tick();
	TestTrue(TEXT("Still fighting"), Fight.Boss.IsActive() && Fight.Boss.GetHealth() == Health && Fight.Boss.GetStage() == 2);
	TestEqual(TEXT("Not told"), Fight.Count(ELogicEventType::BossReset), 0);
	Fight.Player = FVector2D(300.0 - Margin - 1.0, 0.0);
	Fight.Tick();
	TestTrue(TEXT("Asleep beyond it"), Fight.Boss.GetPhase() == EGuardianPhase::Dormant);
	Fight.Player = FVector2D(300.0 - Margin + 1.0, 0.0);
	Fight.Tick();
	TestTrue(TEXT("It only wakes up inside the room"), Fight.Boss.GetPhase() == EGuardianPhase::Dormant);
	return true;
}

CENIZA_WORLD_TEST(FGuardianRoomTest, "CenizaYLuz.Logic.Guardian.NeverLeavesItsRoom")
{
	FFight Fight;
	const double Radius = Fight.Boss.GetParams().Radius;
	// The player hugs the walls of the room, side after side.
	const FVector2D Corners[] = {FVector2D(300.0, 800.0), FVector2D(1500.0, 800.0), FVector2D(1500.0, -800.0), FVector2D(300.0, -800.0)};
	for (const FVector2D& Corner : Corners)
	{
		Fight.Player = Corner;
		for (int32 Index = 0; Index < 600; ++Index)
		{
			Fight.Tick();
			const FVector2D At = Fight.Boss.GetPosition();
			if (At.X < 300.0 + Radius - 1.0e-6 || At.X > 1500.0 - Radius + 1.0e-6 || FMath::Abs(At.Y) > 800.0 - Radius + 1.0e-6)
			{
				AddError(FString::Printf(TEXT("Out of its room at %s"), *At.ToString()));
				return false;
			}
		}
	}
	return true;
}

CENIZA_WORLD_TEST(FGuardianDeadPlayerTest, "CenizaYLuz.Logic.Guardian.DoesNotAttackAFallenPlayer")
{
	FFight Fight;
	Fight.RunUntil(EGuardianPhase::Stalk);
	for (int32 Index = 0; Index < 600; ++Index)
	{
		Fight.Tick(false);
	}
	TestEqual(TEXT("No attack"), Fight.Count(ELogicEventType::BossWindup), 0);
	TestEqual(TEXT("No harm"), Fight.Strikes, 0);
	FGuardian Beaten;
	const FGameCatalog Catalog = MakeAbilityCatalog();
	Beaten.Setup(Catalog.Guardian, Catalog.BossRooms[0], true, BossId);
	Beaten.Step(TestDt, FVector2D(500.0, 0.0), true, 0, Fight.Events, Fight.Out);
	TestTrue(TEXT("Beaten in the save: stays so"), Beaten.GetPhase() == EGuardianPhase::Defeated && !Beaten.IsActive());
	return true;
}

CENIZA_WORLD_TEST(FGuardianSwingAndShotTest, "CenizaYLuz.Logic.Guardian.ASwingCountsOnceWithAShotInBetween")
{
	FFight Fight;
	Fight.RunUntil(EGuardianPhase::Stalk);
	const double Whole = Fight.Boss.GetHealth();
	constexpr int32 Swing = 5;
	constexpr int32 Shot = -3;
	TestEqual(TEXT("The swing"), Fight.Boss.ReceiveHit(Swing, 10.0, Fight.Rng, 1, Fight.Events), 10.0);
	TestEqual(TEXT("A shot in between"), Fight.Boss.ReceiveHit(Shot, 14.0, Fight.Rng, 2, Fight.Events), 14.0);
	TestEqual(TEXT("The same swing, still open"), Fight.Boss.ReceiveHit(Swing, 10.0, Fight.Rng, 3, Fight.Events), 0.0);
	TestEqual(TEXT("The same shot"), Fight.Boss.ReceiveHit(Shot, 14.0, Fight.Rng, 3, Fight.Events), 0.0);
	TestEqual(TEXT("Each once"), Fight.Boss.GetHealth(), Whole - 24.0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
