#include "CenizaCatalog.h"
#include "CenizaCombatTestSupport.h"
#include "CenizaGuardian.h"
#include "CenizaKitTestSupport.h"
#include "CenizaPlayerStrike.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaKitTest;

namespace
{
	/** The 0.20 s of the window in logic steps. */
	constexpr int32 WindowSteps = 12;

	/** A kit whose player has just started a roll at Origin. */
	FCombatKit Rolling(const FVector2D& Origin = FVector2D::ZeroVector)
	{
		FCombatKit Kit = MakeKit();
		Kit.NotifyDodgeStarted(Origin);
		return Kit;
	}

	/** A Brute that warns at a player at (200, 0), taken to the first step of its slam with these roll data. */
	void SlamWith(CenizaTest::FEnemyRun& Run, const FVector2D& Player, bool bWindow, const FVector2D& Origin)
	{
		Run.TickUntil(EEnemyPhase::Windup);
		Run.Context.PlayerPos = Player;
		Run.Context.bDodgeWindow = bWindow;
		Run.Context.DodgeOrigin = Origin;
		Run.TickUntil(EEnemyPhase::Active);
		Run.Tick();
	}

	/** A projectile along +X from the origin, played for one second against this target. */
	void Shoot(const FProjectileTarget& Target, TArray<FProjectileContact>& Contacts, FDodgedAttacks& Dodged)
	{
		FProjectileField Field;
		Field.Spawn({FVector2D::ZeroVector, FVector2D(1.0, 0.0), 600.0, 30.0, 4.0, 3.0, 7, MakeAttackKey(7, 1)});
		for (int32 Index = 0; Index < 60; ++Index)
		{
			Field.Advance(Dt, Target, Contacts, &Dodged);
		}
	}
} // namespace

CENIZA_WORLD_TEST(FDodgeWindowEdgeTest, "CenizaYLuz.Logic.PerfectDodge.TheWindowIsTwoTenthsOfASecond")
{
	TArray<FLogicEvent> Events;
	FCombatKit Kit = Rolling();
	TestTrue(TEXT("At the very start"), Kit.NotifyAttackDodged(MakeAttackKey(1, 1), 0, Events));
	Kit = Rolling();
	Run(Kit, WindowSteps);
	TestTrue(TEXT("At 0.20 s"), Kit.NotifyAttackDodged(MakeAttackKey(1, 1), 0, Events));
	Kit = Rolling();
	Run(Kit, WindowSteps + 1);
	TestFalse(TEXT("A step later it is just a roll"), Kit.NotifyAttackDodged(MakeAttackKey(1, 1), 0, Events));
	Kit = MakeKit();
	TestFalse(TEXT("Without a roll there is nothing"), Kit.NotifyAttackDodged(MakeAttackKey(1, 1), 0, Events));
	return true;
}

CENIZA_WORLD_TEST(FDodgeOneRewardTest, "CenizaYLuz.Logic.PerfectDodge.OneAttackGivesOneReward")
{
	FCombatKit Kit = Rolling();
	Run(Kit, 1, true);
	Kit.GetMutableCharges().SpendForShot();
	Kit.GetMutableCharges().SpendForShot();
	Kit.GetMutableCharges().SpendForShot();
	TArray<FLogicEvent> Events;
	TestTrue(TEXT("Rewarded"), Kit.NotifyAttackDodged(MakeAttackKey(1, 1), 0, Events));
	TestEqual(TEXT("A charge"), Kit.GetCharges().Get(), 1);
	TestTrue(TEXT("And said once"), Events.Num() == 1 && Events[0].Type == ELogicEventType::PerfectDodge);
	TestFalse(TEXT("The same attack again is nothing"), Kit.NotifyAttackDodged(MakeAttackKey(1, 1), 1, Events));
	Kit.NotifyDodgeStarted(FVector2D::ZeroVector);
	TestFalse(TEXT("Not with another roll either"), Kit.NotifyAttackDodged(MakeAttackKey(1, 1), 2, Events));
	TestEqual(TEXT("Still one charge"), Kit.GetCharges().Get(), 1);
	TestTrue(TEXT("The next attack of the same foe is another"), Kit.NotifyAttackDodged(MakeAttackKey(1, 2), 3, Events));
	return true;
}

CENIZA_WORLD_TEST(FDodgeFarTest, "CenizaYLuz.Logic.PerfectDodge.RollingFarFromAnAttackIsNothing")
{
	CenizaTest::FEnemyRun Run(CenizaTest::BruteParams(), FVector2D::ZeroVector, FVector2D(200.0, 0.0));
	SlamWith(Run, FVector2D(1200.0, 0.0), true, FVector2D(900.0, 400.0));
	TestFalse(TEXT("It does not reach the player"), Run.Out.bStrike);
	TestFalse(TEXT("Nor where the roll started"), Run.Out.bNearMiss);
	return true;
}

CENIZA_WORLD_TEST(FDodgeEnemyBlowTest, "CenizaYLuz.Logic.PerfectDodge.AnEnemyBlowWhereTheRollStarted")
{
	CenizaTest::FEnemyRun Run(CenizaTest::BruteParams(), FVector2D::ZeroVector, FVector2D(200.0, 0.0));
	SlamWith(Run, FVector2D(1200.0, 0.0), true, FVector2D(200.0, 0.0));
	TestTrue(TEXT("Reported as dodged"), Run.Out.bNearMiss && !Run.Out.bStrike);
	TestTrue(TEXT("Saying which attack"), Run.Out.Strike.Attack != 0 && Run.Out.Strike.Attack == Run.Enemy.GetAttackKey());
	return true;
}

CENIZA_WORLD_TEST(FDodgeNoWindowTest, "CenizaYLuz.Logic.PerfectDodge.OutOfTheWindowTheStartDoesNotCount")
{
	CenizaTest::FEnemyRun Run(CenizaTest::BruteParams(), FVector2D::ZeroVector, FVector2D(200.0, 0.0));
	SlamWith(Run, FVector2D(1200.0, 0.0), false, FVector2D(200.0, 0.0));
	TestFalse(TEXT("Nothing"), Run.Out.bNearMiss || Run.Out.bStrike);
	return true;
}

CENIZA_WORLD_TEST(FDodgeThroughProjectileTest, "CenizaYLuz.Logic.PerfectDodge.AProjectileCrossedByTheRoll")
{
	TArray<FProjectileContact> Contacts;
	FDodgedAttacks Dodged;
	Shoot({FVector2D(300.0, 0.0), 40.0, true, true, FVector2D(300.0, 100.0)}, Contacts, Dodged);
	TestTrue(TEXT("It flies through"), Contacts.IsEmpty());
	TestTrue(TEXT("And counts once"), Dodged.Num() == 1 && Dodged[0] == MakeAttackKey(7, 1));
	Dodged.Reset();
	Shoot({FVector2D(300.0, 0.0), 40.0, true}, Contacts, Dodged);
	TestTrue(TEXT("Late in the roll it is only a roll"), Contacts.IsEmpty() && Dodged.IsEmpty());
	return true;
}

CENIZA_WORLD_TEST(FDodgeProjectileAtStartTest, "CenizaYLuz.Logic.PerfectDodge.AProjectileWhereTheRollStarted")
{
	TArray<FProjectileContact> Contacts;
	FDodgedAttacks Dodged;
	Shoot({FVector2D(300.0, 500.0), 40.0, false, true, FVector2D(300.0, 0.0)}, Contacts, Dodged);
	TestTrue(TEXT("No contact"), Contacts.IsEmpty());
	TestEqual(TEXT("Dodged"), Dodged.Num(), 1);
	Dodged.Reset();
	Shoot({FVector2D(300.0, 500.0), 40.0, false, true, FVector2D(300.0, -500.0)}, Contacts, Dodged);
	TestTrue(TEXT("Far from both, nothing"), Contacts.IsEmpty() && Dodged.IsEmpty());
	return true;
}

CENIZA_WORLD_TEST(FDodgeGuardianTest, "CenizaYLuz.Logic.PerfectDodge.TheGuardiansBlowAndItsShards")
{
	FBossRoomDef Room;
	Room.Area = FBox2D(FVector2D(-2000.0), FVector2D(2000.0));
	FGuardian Boss;
	Boss.Setup(CenizaAbilityTest::GuardianNumbers(), Room, false, 5000);
	FRng Rng{1};
	TArray<FLogicEvent> Events;
	FGuardianOutput Out;
	// Close by, until its sweep comes out (it turns while it warns); then away, with the roll started where it was.
	const FVector2D Close(300.0, 0.0);
	for (int32 Step = 0; Step < 600 && Boss.GetPhase() != EGuardianPhase::Strike; ++Step)
	{
		Boss.Step(Dt, Close, true, Step, Events, Out);
	}
	const FVector2D Away(-900.0, 0.0);
	bool bReported = false;
	for (int32 Step = 0; Step < 600 && !bReported && Boss.GetPhase() != EGuardianPhase::Recover; ++Step)
	{
		Boss.Step(Dt, Away, true, Step, Events, Out, &Close);
		bReported = Out.bNearMiss;
	}
	TestTrue(TEXT("The blow is reported as dodged"), bReported && !Out.bStrike && Out.Strike.Attack != 0);

	// Hurt down to its second stage, which begins with the shards.
	const uint64 Sweep = Out.Strike.Attack;
	Boss.ReceiveHit(1, 1000.0 * 0.21, Rng, 0, Events);
	TArray<uint64> Volley;
	for (int32 Step = 0; Step < 900 && Volley.IsEmpty(); ++Step)
	{
		Boss.Step(Dt, Away, true, Step, Events, Out);
		for (const FProjectileSpawn& Shard : Out.Projectiles)
		{
			Volley.Add(Shard.Attack);
		}
	}
	TestTrue(TEXT("A volley"), Volley.Num() > 1);
	for (const uint64 Attack : Volley)
	{
		TestTrue(TEXT("Is one attack, and a new one"), Attack == Volley[0] && Attack != Sweep);
	}
	return true;
}

CENIZA_WORLD_TEST(FDodgeResetTest, "CenizaYLuz.Logic.PerfectDodge.ComingBackClosesTheWindowAndTheCounter")
{
	FCombatKit Kit = Rolling();
	TArray<FLogicEvent> Events;
	Kit.NotifyAttackDodged(MakeAttackKey(1, 1), 0, Events);
	Kit.Reset();
	FVector2D Origin;
	TestFalse(TEXT("No window"), Kit.GetDodgeOrigin(Origin));
	TestFalse(TEXT("No counter"), Kit.IsCounterReady());
	return true;
}

CENIZA_WORLD_TEST(FCounterSpentTest, "CenizaYLuz.Logic.Counter.TheFirstSwingThatConnectsSpendsIt")
{
	FCombatKit Kit = Rolling();
	TArray<FLogicEvent> Events;
	Kit.NotifyAttackDodged(MakeAttackKey(1, 1), 0, Events);
	TestEqual(TEXT("The first swing carries it"), Kit.GetBladeFactor(1), 1.75);
	// Swing 1 hits nothing: it is still waiting for swing 2.
	TestTrue(TEXT("A miss does not spend it"), Kit.IsCounterReady());
	Kit.NotifyBladeHit(2);
	TestFalse(TEXT("Spent"), Kit.IsCounterReady());
	TestTrue(TEXT("The whole of that swing keeps it"), Kit.IsCounterBlow(2) && Kit.GetBladeFactor(2) == 1.75);
	TestTrue(TEXT("The next one does not"), !Kit.IsCounterBlow(3) && Kit.GetBladeFactor(3) == 1.0);
	return true;
}

CENIZA_WORLD_TEST(FCounterRunsOutTest, "CenizaYLuz.Logic.Counter.ItWaitsTwoSecondsAndAHalf")
{
	FCombatKit Kit = Rolling();
	TArray<FLogicEvent> Events;
	Kit.NotifyAttackDodged(MakeAttackKey(1, 1), 0, Events);
	Run(Kit, 149);
	TestTrue(TEXT("Still there"), Kit.IsCounterReady() && Kit.GetCounterFractionLeft() > 0.0);
	Run(Kit, 1);
	TestTrue(TEXT("Gone"), !Kit.IsCounterReady() && Kit.GetBladeFactor(1) == 1.0);
	return true;
}

CENIZA_WORLD_TEST(FCounterStaggersHeavyTest, "CenizaYLuz.Logic.Counter.ItStaggersTheHeavyOnes")
{
	CenizaTest::FEnemyRun Run(CenizaTest::BruteParams(), FVector2D::ZeroVector, FVector2D(600.0, 0.0));
	Run.FinishSpawn();
	Run.Enemy.ReceiveHit(1, 10.0, FVector2D(100.0, 0.0), Run.Rng, 0, Run.Events);
	TestTrue(TEXT("A common blow does not"), Run.Enemy.GetPhase() != EEnemyPhase::Stagger);
	Run.Enemy.ReceiveHit(2, 10.0, FVector2D(100.0, 0.0), Run.Rng, 0, Run.Events, true);
	TestTrue(TEXT("The counter does"), Run.Enemy.GetPhase() == EEnemyPhase::Stagger);
	return true;
}

CENIZA_WORLD_TEST(FCounterStaggersMidAttackTest, "CenizaYLuz.Logic.Counter.ItCutsAnAttackUnderWay")
{
	CenizaTest::FEnemyRun Run(CenizaTest::ChargerParams(), FVector2D::ZeroVector, FVector2D(150.0, 0.0));
	Run.TickUntil(EEnemyPhase::Active);
	FStrikeSpec Strike;
	Strike.AttackerPos = Run.Enemy.GetPosition() + FVector2D(100.0, 0.0);
	Strike.FacingYaw = UE_DOUBLE_PI;
	Strike.Range = 190.0;
	Strike.HalfArc = 1.1;
	Strike.Damage = 5.0;
	Strike.SwingId = 1;
	ApplyStrike(Strike, MakeArrayView(&Run.Enemy, 1), Run.Rng, 0, Run.Events);
	TestTrue(TEXT("A common blow lets the attack go on"), Run.Enemy.GetPhase() == EEnemyPhase::Active);
	Strike.SwingId = 2;
	Strike.bCounter = true;
	ApplyStrike(Strike, MakeArrayView(&Run.Enemy, 1), Run.Rng, 0, Run.Events);
	TestTrue(TEXT("The counter cuts it"), Run.Enemy.GetPhase() == EEnemyPhase::Stagger);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
