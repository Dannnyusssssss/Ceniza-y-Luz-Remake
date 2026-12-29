#include "CenizaKitTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaKitTest;

CENIZA_WORLD_TEST(FChargesFreeInCalmTest, "CenizaYLuz.Logic.Charges.OutOfAFightThePulseIsFree")
{
	FCombatKit Kit = MakeKit();
	FPulse Pulse;
	TArray<FLogicEvent> Events;
	for (int32 Shot = 0; Shot < 5; ++Shot)
	{
		TestTrue(TEXT("It fires"), FireAt(Kit, Pulse, {}, Events));
	}
	TestEqual(TEXT("Still full"), Kit.GetCharges().Get(), 3);
	TestFalse(TEXT("No fight"), Kit.IsInCombat());
	return true;
}

CENIZA_WORLD_TEST(FChargesSpentInFightTest, "CenizaYLuz.Logic.Charges.InAFightEachShotTakesOne")
{
	FCombatKit Kit = MakeKit();
	Run(Kit, 1, true);
	FPulse Pulse;
	TArray<FLogicEvent> Events;
	for (int32 Shot = 0; Shot < 3; ++Shot)
	{
		TestTrue(TEXT("It fires"), FireAt(Kit, Pulse, {}, Events));
		TestEqual(TEXT("One less"), Kit.GetCharges().Get(), 2 - Shot);
	}
	Events.Reset();
	TestFalse(TEXT("The fourth does not leave"), FireAt(Kit, Pulse, {}, Events));
	TestTrue(TEXT("And it is said"), Events.Num() == 1 && Events[0].Type == ELogicEventType::PulseEmpty);
	TestEqual(TEXT("And counted for the HUD"), Kit.GetCharges().GetDryShots(), 1u);
	return true;
}

CENIZA_WORLD_TEST(FChargesKeepTheWaitTest, "CenizaYLuz.Logic.Charges.ShotsAreNeverCloserThanTheWait")
{
	FCombatKit Kit = MakeKit();
	Run(Kit, 1, true);
	FPulse Pulse;
	const FPulseParams Params = EvenPulse();
	TArray<FLogicEvent> Events;
	TArray<FPulseHit> Hits;
	TArray<int32> Fired;
	for (int32 Step = 0; Step < 300; ++Step)
	{
		if (Pulse.TryFire(FVector2D::ZeroVector, 0.0, 1.0, Params, Step, Events, &Kit.GetMutableCharges()))
		{
			Fired.Add(Step);
		}
		Pulse.Advance(Dt, Params, {}, {}, Step, Events, Hits);
	}
	// 1.1 s are 66 steps: the three charges leave at that pace and no more.
	TestTrue(TEXT("Three shots, 66 steps apart"), Fired == TArray<int32>({0, 66, 132}));
	return true;
}

CENIZA_WORLD_TEST(FChargesFromBlowsTest, "CenizaYLuz.Logic.Charges.ThreeSwingsThatConnectGiveOneBack")
{
	FCombatKit Kit = MakeKit();
	Run(Kit, 1, true);
	Kit.GetMutableCharges().SpendForShot();
	Kit.GetMutableCharges().SpendForShot();
	// The same swing reaching again, or a second foe, is the same blow.
	Kit.NotifyBladeHit(1);
	Kit.NotifyBladeHit(1);
	Kit.NotifyBladeHit(2);
	TestEqual(TEXT("Two blows are not enough"), Kit.GetCharges().Get(), 1);
	TestEqual(TEXT("Two counted"), Kit.GetCharges().GetHits(), 2);
	Kit.NotifyBladeHit(3);
	TestEqual(TEXT("The third gives one"), Kit.GetCharges().Get(), 2);
	TestEqual(TEXT("And the count starts over"), Kit.GetCharges().GetHits(), 0);
	return true;
}

CENIZA_WORLD_TEST(FChargesNothingSavedTest, "CenizaYLuz.Logic.Charges.WithTheChargesFullNothingIsSavedUp")
{
	FCombatKit Kit = MakeKit();
	Run(Kit, 1, true);
	for (int32 Swing = 1; Swing <= 5; ++Swing)
	{
		Kit.NotifyBladeHit(Swing);
	}
	Kit.GetMutableCharges().SpendForShot();
	Kit.NotifyBladeHit(6);
	Kit.NotifyBladeHit(7);
	TestEqual(TEXT("The blows before the shot do not count"), Kit.GetCharges().Get(), 2);
	return true;
}

CENIZA_WORLD_TEST(FChargesCalmRefillTest, "CenizaYLuz.Logic.Charges.FullAfterThreeSecondsWithoutAFight")
{
	FCombatKit Kit = MakeKit();
	Run(Kit, 1, true);
	Kit.GetMutableCharges().SpendForShot();
	Run(Kit, 179);
	TestTrue(TEXT("Not yet"), Kit.IsInCombat() && Kit.GetCharges().Get() == 2);
	Run(Kit, 1);
	TestTrue(TEXT("At three seconds the fight is over and they are full"), !Kit.IsInCombat() && Kit.GetCharges().Get() == 3);
	return true;
}

CENIZA_WORLD_TEST(FChargesAlertAgainTest, "CenizaYLuz.Logic.Charges.AnAlertStartsTheCalmAgain")
{
	FCombatKit Kit = MakeKit();
	Run(Kit, 1, true);
	Kit.GetMutableCharges().SpendForShot();
	Run(Kit, 120);
	Run(Kit, 1, true);
	Run(Kit, 120);
	TestTrue(TEXT("Still fighting"), Kit.IsInCombat());
	TestEqual(TEXT("And not refilled"), Kit.GetCharges().Get(), 2);
	return true;
}

CENIZA_WORLD_TEST(FChargesRestTest, "CenizaYLuz.Logic.Charges.RestingFillsThem")
{
	FCombatKit Kit = MakeKit();
	Run(Kit, 1, true);
	Kit.GetMutableCharges().SpendForShot();
	Kit.GetMutableCharges().SpendForShot();
	Kit.Rest();
	TestEqual(TEXT("Full"), Kit.GetCharges().Get(), 3);
	return true;
}

CENIZA_WORLD_TEST(FChargesPuzzleRefundTest, "CenizaYLuz.Logic.Charges.ATorchOrAPrismGivesTheChargeBack")
{
	for (const EPulseTargetKind Kind : {EPulseTargetKind::Torch, EPulseTargetKind::Prism})
	{
		FCombatKit Kit = MakeKit();
		Run(Kit, 1, true);
		FPulse Pulse;
		TArray<FLogicEvent> Events;
		const FPulseTarget Piece{5, Kind, FVector2D(600.0, 0.0), 70.0};
		TestTrue(TEXT("It fires"), FireAt(Kit, Pulse, MakeArrayView(&Piece, 1), Events));
		TestEqual(TEXT("The charge is back"), Kit.GetCharges().Get(), 3);
	}
	return true;
}

CENIZA_WORLD_TEST(FChargesNoRefundTest, "CenizaYLuz.Logic.Charges.NothingElseGivesItBack")
{
	FCombatKit Kit = MakeKit();
	Run(Kit, 1, true);
	FPulse Pulse;
	TArray<FLogicEvent> Events;
	const FPulseTarget Crystal{5, EPulseTargetKind::Crystal, FVector2D(600.0, 0.0), 70.0};
	FireAt(Kit, Pulse, MakeArrayView(&Crystal, 1), Events);
	FireAt(Kit, Pulse, {}, Events);
	TestEqual(TEXT("Both are spent"), Kit.GetCharges().Get(), 1);
	return true;
}

CENIZA_WORLD_TEST(FChargesFoeStartsFightTest, "CenizaYLuz.Logic.Charges.AShotThatReachesAFoeStartsTheFight")
{
	FCombatKit Kit = MakeKit();
	FPulse Pulse;
	TArray<FLogicEvent> Events;
	const FPulseTarget Foe{1, EPulseTargetKind::Enemy, FVector2D(600.0, 0.0), 45.0};
	FireAt(Kit, Pulse, MakeArrayView(&Foe, 1), Events);
	TestTrue(TEXT("The fight is on"), Kit.IsInCombat());
	TestEqual(TEXT("The shot that started it was free"), Kit.GetCharges().Get(), 3);
	FireAt(Kit, Pulse, MakeArrayView(&Foe, 1), Events);
	TestEqual(TEXT("The next one is not"), Kit.GetCharges().Get(), 2);
	return true;
}

CENIZA_WORLD_TEST(FChargesCombatRuleTest, "CenizaYLuz.Logic.Charges.AFightIsAnAlertAWaveOrTheBoss")
{
	TestFalse(TEXT("Nothing"), IsCombatAlert({}));
	TestTrue(TEXT("An enemy that has noticed"), IsCombatAlert({true, false, false}));
	TestTrue(TEXT("A wave of the arena"), IsCombatAlert({false, true, false}));
	TestTrue(TEXT("The boss"), IsCombatAlert({false, false, true}));
	return true;
}

CENIZA_WORLD_TEST(FChargesNewNumbersTest, "CenizaYLuz.Logic.Charges.NewNumbersKeepWhatIsHeld")
{
	FCombatKit Kit = MakeKit();
	FCombatKitParams More = KitParams();
	More.Charges.Max = 4;
	Kit.SetParams(More);
	TestEqual(TEXT("Out of a fight the new one comes full"), Kit.GetCharges().Get(), 4);
	Run(Kit, 1, true);
	Kit.GetMutableCharges().SpendForShot();
	Kit.GetMutableCharges().SpendForShot();
	Kit.SetParams(More);
	TestEqual(TEXT("In a fight nothing is given"), Kit.GetCharges().Get(), 2);
	More.Charges.Max = 1;
	Kit.SetParams(More);
	TestEqual(TEXT("Never above the new most"), Kit.GetCharges().Get(), 1);
	return true;
}

CENIZA_WORLD_TEST(FChargesCatalogRangeTest, "CenizaYLuz.Logic.Catalog.CombatKitOutOfRangeFails")
{
	const auto Fails = [](void (*Change)(FCombatKitParams&))
	{
		FGameCatalog Catalog = CenizaWorldTest::MakeCatalog();
		Change(Catalog.Kit);
		TArray<FString> Errors;
		return !ValidateCatalog(Catalog, Errors);
	};
	TestTrue(TEXT("No charges"), Fails([](FCombatKitParams& Kit) { Kit.Charges.Max = 0; }));
	TestTrue(TEXT("A charge for no blows"), Fails([](FCombatKitParams& Kit) { Kit.Charges.HitsPerCharge = 0; }));
	TestTrue(TEXT("No window"), Fails([](FCombatKitParams& Kit) { Kit.PerfectDodge.Window = 0.0; }));
	TestTrue(TEXT("A freeze too long"), Fails([](FCombatKitParams& Kit) { Kit.PerfectDodge.HitStop = 1.0; }));
	TestTrue(TEXT("A counter that weakens"), Fails([](FCombatKitParams& Kit) { Kit.Counter.DamageFactor = 0.5; }));
	TestTrue(TEXT("Not a number"), Fails([](FCombatKitParams& Kit) { Kit.Counter.Duration = std::numeric_limits<double>::quiet_NaN(); }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
