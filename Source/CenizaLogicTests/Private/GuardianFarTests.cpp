#include "CenizaAbilityTestWorld.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

/* The Guardian against a player who keeps away. */

namespace
{
	constexpr double WalkPace = 240.0;

	/** The Guardian in a room with space to keep away from it. */
	struct FOpenFight
	{
		FGuardian Boss;
		TArray<FLogicEvent> Events;
		FGuardianOutput Out;
		FVector2D Player = FVector2D(1500.0, 0.0);
		FVector2D Pace = FVector2D::ZeroVector;
		int32 Strikes = 0;

		explicit FOpenFight(const FGuardianParams& Params = GuardianNumbers())
		{
			FBossRoomDef Room;
			Room.Id = BossIds::Guardian;
			Room.Area = Box(0.0, 0.0, 5000.0, 5000.0);
			Boss.Setup(Params, Room, false, 900);
		}

		void Tick()
		{
			Player += Pace * TestDt;
			Boss.Step(TestDt, Player, true, 0, Events, Out);
			Strikes += Out.bStrike ? 1 : 0;
		}

		bool RunUntil(EGuardianPhase Phase, double Limit = 30.0)
		{
			for (int32 Index = 0; Index < FMath::RoundToInt32(Limit / TestDt); ++Index)
			{
				if (Boss.GetPhase() == Phase)
				{
					return true;
				}
				Tick();
			}
			return false;
		}

		/** Waits for the next attack with the player this far, on the side of the middle of the room. */
		EGuardianAttack NextAt(double Distance)
		{
			RunUntil(EGuardianPhase::Stalk);
			const double Side = Boss.GetPosition().X > 0.0 ? -1.0 : 1.0;
			Player = Boss.GetPosition() + FVector2D(Side * Distance, 0.0);
			RunUntil(EGuardianPhase::Windup);
			return Boss.GetAttack();
		}
	};

	FGuardianParams SpikesFromAfar()
	{
		FGuardianParams Params = GuardianNumbers();
		Params.Far = {EGuardianAttack::Spikes};
		return Params;
	}
} // namespace

CENIZA_WORLD_TEST(FGuardianFarPaceTest, "CenizaYLuz.Logic.Guardian.FarAwayItComesFasterAndAnswersSooner")
{
	const FGuardianParams Params = GuardianNumbers();
	for (const double Distance : {1500.0, 550.0})
	{
		FOpenFight Fight;
		Fight.Player = FVector2D(Distance, 0.0);
		TestTrue(TEXT("Stalks"), Fight.RunUntil(EGuardianPhase::Stalk));
		Fight.Tick();
		const double Moved = FVector2D::Distance(Fight.Boss.GetPosition(), Fight.Boss.GetPreviousPosition());
		TestEqual(TEXT("Its pace"), Moved, (Distance > Params.FarDistance ? Params.FarSpeed : Params.Speed) * TestDt, 1.0e-6);
	}
	FOpenFight Fight;
	TestTrue(TEXT("Stalks"), Fight.RunUntil(EGuardianPhase::Stalk));
	int32 Steps = 0;
	while (Fight.Boss.GetPhase() == EGuardianPhase::Stalk && Steps < 600)
	{
		Fight.Tick();
		++Steps;
	}
	TestEqual(TEXT("The wait from afar"), Steps * TestDt, Params.FarStalk, 2.0 * TestDt);
	return true;
}

CENIZA_WORLD_TEST(FGuardianFarPatternTest, "CenizaYLuz.Logic.Guardian.TheFarPatternDoesNotUseUpTheUsualOne")
{
	FOpenFight Fight;
	TestTrue(TEXT("Far 1"), Fight.NextAt(1500.0) == EGuardianAttack::Shards);
	TestTrue(TEXT("Far 2"), Fight.NextAt(1500.0) == EGuardianAttack::Spikes);
	TestTrue(TEXT("Far 3, round again"), Fight.NextAt(1500.0) == EGuardianAttack::Shards);
	TestTrue(TEXT("The usual one from its start"), Fight.NextAt(200.0) == EGuardianAttack::Sweep);
	TestTrue(TEXT("Far 4, where it was"), Fight.NextAt(1500.0) == EGuardianAttack::Spikes);
	TestTrue(TEXT("Usual 2"), Fight.NextAt(200.0) == EGuardianAttack::Sweep);
	TestTrue(TEXT("Usual 3"), Fight.NextAt(200.0) == EGuardianAttack::Spikes);
	Fight.Boss.Reset();
	TestTrue(TEXT("From the start after going back to sleep"), Fight.NextAt(1500.0) == EGuardianAttack::Shards);
	return true;
}

CENIZA_WORLD_TEST(FGuardianFarLeadTest, "CenizaYLuz.Logic.Guardian.SpikesFromAfarAreMarkedAhead")
{
	const FGuardianParams Params = SpikesFromAfar();
	{
		FOpenFight Fight(Params);
		Fight.Player = FVector2D(1800.0, -400.0);
		Fight.Pace = FVector2D(0.0, WalkPace);
		TestTrue(TEXT("Warns"), Fight.RunUntil(EGuardianPhase::Windup));
		const FVector2D Ahead = Fight.Player + Fight.Pace * Params.FarSpikesLead;
		TestTrue(TEXT("Where a walker is heading"), Fight.Boss.GetSpikes()[0].Equals(Ahead, 0.1));
	}
	{
		FOpenFight Fight(Params);
		TestTrue(TEXT("Warns"), Fight.RunUntil(EGuardianPhase::Windup));
		TestTrue(TEXT("Under a player who stands"), Fight.Boss.GetSpikes()[0].Equals(Fight.Player, 0.1));
	}
	// A jump and a Dash just before the attack are not running: nothing is led.
	for (const bool bDash : {false, true})
	{
		FOpenFight Fight(Params);
		Fight.Player = FVector2D(2500.0, 0.0);
		TestTrue(TEXT("Stalks"), Fight.RunUntil(EGuardianPhase::Stalk));
		for (int32 Step = 0; Step < 34; ++Step)
		{
			Fight.Tick();
		}
		if (bDash)
		{
			Fight.Pace = FVector2D(0.0, 2700.0);
		}
		else
		{
			Fight.Player.Y += 900.0;
		}
		TestTrue(TEXT("Warns"), Fight.RunUntil(EGuardianPhase::Windup));
		TestTrue(TEXT("Under the player"), Fight.Boss.GetSpikes()[0].Equals(Fight.Player, 0.1));
	}
	{
		// The very first steps: the pace is not known yet.
		FGuardianParams Quick = Params;
		Quick.Awaken = 0.0;
		Quick.FarStalk = 0.05;
		FOpenFight Fight(Quick);
		Fight.Pace = FVector2D(0.0, WalkPace);
		TestTrue(TEXT("Warns"), Fight.RunUntil(EGuardianPhase::Windup));
		TestTrue(TEXT("Under the player"), Fight.Boss.GetSpikes()[0].Equals(Fight.Player, 0.1));
	}
	{
		FOpenFight Fight(Params);
		Fight.Player = FVector2D(3000.0, 4300.0);
		Fight.Pace = FVector2D(0.0, WalkPace);
		TestTrue(TEXT("Warns"), Fight.RunUntil(EGuardianPhase::Windup));
		for (const FVector2D& Spike : Fight.Boss.GetSpikes())
		{
			TestTrue(TEXT("Never past the walls"), Spike.Y <= 5000.0 - Params.Spikes.EdgeMargin + 0.1);
		}
	}
	return true;
}

CENIZA_WORLD_TEST(FGuardianFarFairTest, "CenizaYLuz.Logic.Guardian.TurningBackEscapesTheSpikesFromAfar")
{
	for (int32 Heading = 0; Heading < 8; ++Heading)
	{
		const double Angle = Heading * UE_DOUBLE_PI / 4.0;
		const FVector2D Pace = FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * WalkPace;
		for (const bool bTurns : {false, true})
		{
			FOpenFight Fight(SpikesFromAfar());
			Fight.Player = FVector2D(2200.0, 0.0);
			Fight.Pace = Pace;
			TestTrue(TEXT("Warns"), Fight.RunUntil(EGuardianPhase::Windup));
			Fight.Pace = bTurns ? -Pace : Pace;
			TestTrue(TEXT("Strikes and recovers"), Fight.RunUntil(EGuardianPhase::Recover));
			TestEqual(FString::Printf(TEXT("Heading %d, turns %d"), Heading, bTurns ? 1 : 0), Fight.Strikes, bTurns ? 0 : 1);
		}
	}
	return true;
}

CENIZA_WORLD_TEST(FGuardianFarRangeTest, "CenizaYLuz.Logic.Guardian.BadNumbersForAFarPlayerAreRefused")
{
	const double NaN = std::numeric_limits<double>::quiet_NaN();
	const double Infinite = std::numeric_limits<double>::infinity();
	const auto Refused = [this](const TCHAR* Field, TFunctionRef<void(FGuardianParams&)> Break)
	{
		FGuardianParams Params = GuardianNumbers();
		Break(Params);
		TArray<FString> Errors;
		TestFalse(FString::Printf(TEXT("Refused: %s"), Field), ValidateGuardian(Params, Errors));
		TestTrue(FString::Printf(TEXT("Named: %s"), Field),
			Errors.ContainsByPredicate([Field](const FString& Error) { return Error.Contains(Field); }));
	};
	for (const double Bad : {NaN, Infinite, -1.0, 360.0, 439.0})
	{
		Refused(TEXT("farDistance"), [Bad](FGuardianParams& P) { P.FarDistance = Bad; });
	}
	for (const double Bad : {NaN, Infinite, 209.0, 1001.0})
	{
		Refused(TEXT("farSpeed"), [Bad](FGuardianParams& P) { P.FarSpeed = Bad; });
	}
	for (const double Bad : {NaN, Infinite, 0.0, -0.1, 1.4})
	{
		Refused(TEXT("farStalk"), [Bad](FGuardianParams& P) { P.FarStalk = Bad; });
	}
	for (const double Bad : {NaN, Infinite, -0.1, 2.1})
	{
		Refused(TEXT("farSpikesLead"), [Bad](FGuardianParams& P) { P.FarSpikesLead = Bad; });
	}
	Refused(TEXT("patterns.far"), [](FGuardianParams& P) { P.Far.Reset(); });
	Refused(TEXT("patterns.far"), [](FGuardianParams& P) { P.Far.Add(EGuardianAttack::Sweep); });
	Refused(TEXT("patterns.far"), [](FGuardianParams& P) { P.Far.Init(EGuardianAttack::Shards, MaxGuardianPattern + 1); });
	TArray<FString> Errors;
	TestTrue(TEXT("The good ones pass"), ValidateGuardian(GuardianNumbers(), Errors));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
