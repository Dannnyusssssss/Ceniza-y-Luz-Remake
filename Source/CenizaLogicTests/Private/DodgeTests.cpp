#include "CenizaDodge.h"
#include "CenizaFixedStep.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	constexpr double DodgeTolerance = 1e-6;
	const FVector2D Ahead(1.0, 0.0);

	/** Advances n steps, counting steps from StartStep. */
	void Advance(FDodge& Dodge, int32 Steps, TArray<FLogicEvent>& Events, int64 StartStep = 1)
	{
		const FDodgeParams Params = CenizaTest::DodgeParams();
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			Dodge.Advance(FixedStepSeconds, Params, StartStep + Index, Events);
		}
	}

	int32 CountEvents(const TArray<FLogicEvent>& Events, ELogicEventType Type)
	{
		int32 Count = 0;
		for (const FLogicEvent& Event : Events)
		{
			Count += Event.Type == Type ? 1 : 0;
		}
		return Count;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDodgeStartTest, "CenizaYLuz.Logic.Dodge.Start", CENIZA_LOGIC_TEST_FLAGS)
bool FDodgeStartTest::RunTest(const FString& Parameters)
{
	TArray<FLogicEvent> Events;
	FDodge Dodge;
	TestEqual(TEXT("Starts ready"), Dodge.GetPhase(), EDodgePhase::Ready);
	TestEqual(TEXT("Speed is 0 when not rolling"), Dodge.GetSpeed(CenizaTest::DodgeParams()), 0.0);

	TestFalse(TEXT("No direction, no roll"), Dodge.TryStart(FVector2D::ZeroVector, 1, Events));
	TestFalse(TEXT("NaN direction, no roll"), Dodge.TryStart(FVector2D(NAN, 0.0), 1, Events));
	TestEqual(TEXT("Still ready"), Dodge.GetPhase(), EDodgePhase::Ready);
	TestEqual(TEXT("No events for refused starts"), Events.Num(), 0);

	TestTrue(TEXT("Starts toward a direction"), Dodge.TryStart(FVector2D(3.0, 4.0), 7, Events));
	TestEqual(TEXT("Rolling"), Dodge.GetPhase(), EDodgePhase::Dodging);
	TestEqual(TEXT("Direction is normalized"), Dodge.GetDirection().Size(), 1.0, DodgeTolerance);
	TestEqual(TEXT("Direction X"), Dodge.GetDirection().X, 0.6, DodgeTolerance);
	TestFalse(TEXT("Cannot start again while rolling"), Dodge.TryStart(Ahead, 8, Events));

	TestEqual(TEXT("One started event"), CountEvents(Events, ELogicEventType::DodgeStarted), 1);
	TestEqual(TEXT("It carries the step"), Events[0].Step, static_cast<int64>(7));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDodgeSpeedTest, "CenizaYLuz.Logic.Dodge.SpeedCurve", CENIZA_LOGIC_TEST_FLAGS)
bool FDodgeSpeedTest::RunTest(const FString& Parameters)
{
	const FDodgeParams Params = CenizaTest::DodgeParams();
	TArray<FLogicEvent> Events;
	FDodge Dodge;
	Dodge.TryStart(Ahead, 0, Events);
	TestEqual(TEXT("Starts at the start speed"), Dodge.GetSpeed(Params), Params.StartSpeed, DodgeTolerance);
	TestEqual(TEXT("Progress 0"), Dodge.GetProgress(Params), 0.0, DodgeTolerance);

	double Previous = Dodge.GetSpeed(Params);
	bool bNeverFaster = true;
	for (int32 Step = 1; Step <= 25; ++Step)
	{
		Advance(Dodge, 1, Events, Step);
		const double Speed = Dodge.GetSpeed(Params);
		bNeverFaster = bNeverFaster && Speed <= Previous + DodgeTolerance && Speed >= Params.EndSpeed - DodgeTolerance;
		Previous = Speed;
		if (Step == 10)
		{
			const double T = (10.0 / FixedStepHz) / Params.Duration;
			const double Expected = Params.StartSpeed + (Params.EndSpeed - Params.StartSpeed) * (1.0 - (1.0 - T) * (1.0 - T));
			TestEqual(TEXT("Speed follows the ease-out curve"), Dodge.GetSpeed(Params), Expected, 1e-6);
		}
	}
	TestTrue(TEXT("Speed only brakes, between the start and end speeds"), bNeverFaster);
	TestTrue(TEXT("Near the end speed at the end"), Previous < Params.EndSpeed + 20.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDodgeInvulnerabilityTest, "CenizaYLuz.Logic.Dodge.InvulnerabilityWindow", CENIZA_LOGIC_TEST_FLAGS)
bool FDodgeInvulnerabilityTest::RunTest(const FString& Parameters)
{
	const FDodgeParams Params = CenizaTest::DodgeParams();
	TArray<FLogicEvent> Events;
	FDodge Dodge;
	TestFalse(TEXT("Not invulnerable when ready"), Dodge.IsInvulnerable(Params));
	Dodge.TryStart(Ahead, 0, Events);
	TestFalse(TEXT("Not invulnerable at the very start (before 0.04 s)"), Dodge.IsInvulnerable(Params));

	// Window is [0.04, 0.32): step 3 is 0.05 s, step 19 is 0.3167 s, step 20 is 0.3333 s.
	for (int32 Step = 1; Step <= 26; ++Step)
	{
		Advance(Dodge, 1, Events, Step);
		const bool bExpected = Step >= 3 && Step <= 19;
		TestEqual(*FString::Printf(TEXT("Invulnerable at step %d"), Step), Dodge.IsInvulnerable(Params), bExpected);
	}
	TestFalse(TEXT("Not invulnerable after the roll"), Dodge.IsInvulnerable(Params));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDodgeCooldownTest, "CenizaYLuz.Logic.Dodge.DurationAndCooldown", CENIZA_LOGIC_TEST_FLAGS)
bool FDodgeCooldownTest::RunTest(const FString& Parameters)
{
	const FDodgeParams Params = CenizaTest::DodgeParams();
	TArray<FLogicEvent> Events;
	FDodge Dodge;
	Dodge.TryStart(Ahead, 0, Events);

	// 0.42 s is 25.2 steps: the roll ends at step 26.
	Advance(Dodge, 25, Events);
	TestEqual(TEXT("Still rolling after 25 steps"), Dodge.GetPhase(), EDodgePhase::Dodging);
	TestEqual(TEXT("No end event yet"), CountEvents(Events, ELogicEventType::DodgeEnded), 0);
	Advance(Dodge, 1, Events, 26);
	TestEqual(TEXT("Cooldown at step 26"), Dodge.GetPhase(), EDodgePhase::Cooldown);
	TestEqual(TEXT("One end event"), CountEvents(Events, ELogicEventType::DodgeEnded), 1);
	TestEqual(TEXT("Speed is 0 in the cooldown"), Dodge.GetSpeed(Params), 0.0);
	TestFalse(TEXT("Not invulnerable in the cooldown"), Dodge.IsInvulnerable(Params));
	TestFalse(TEXT("Cannot roll in the cooldown"), Dodge.TryStart(Ahead, 27, Events));

	// Cooldown 0.3 s counted from the end of the roll (0.0133 s already in): ready at step 44.
	Advance(Dodge, 17, Events, 27);
	TestEqual(TEXT("Cooldown at step 43"), Dodge.GetPhase(), EDodgePhase::Cooldown);
	Advance(Dodge, 1, Events, 44);
	TestEqual(TEXT("Ready at step 44"), Dodge.GetPhase(), EDodgePhase::Ready);
	TestTrue(TEXT("Can roll again"), Dodge.TryStart(Ahead, 45, Events));
	TestEqual(TEXT("Second started event"), CountEvents(Events, ELogicEventType::DodgeStarted), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDodgeCooldownFactorTest, "CenizaYLuz.Logic.Dodge.CooldownFactor", CENIZA_LOGIC_TEST_FLAGS)
bool FDodgeCooldownFactorTest::RunTest(const FString& Parameters)
{
	TArray<FLogicEvent> Events;
	FDodge Dodge;
	Dodge.SetCooldownFactor(0.5);
	Dodge.TryStart(Ahead, 0, Events);
	Advance(Dodge, 26, Events);
	TestEqual(TEXT("In the cooldown"), Dodge.GetPhase(), EDodgePhase::Cooldown);
	// Half the cooldown is 0.15 s: ready 9 steps later (0.0133 + 9/60 = 0.1633), not 8 (0.1467).
	Advance(Dodge, 8, Events, 27);
	TestEqual(TEXT("Cooldown at 8 steps"), Dodge.GetPhase(), EDodgePhase::Cooldown);
	Advance(Dodge, 1, Events, 35);
	TestEqual(TEXT("Ready after 9 steps"), Dodge.GetPhase(), EDodgePhase::Ready);

	Dodge.SetCooldownFactor(7.0);
	TestEqual(TEXT("Factor above 1 is clamped"), Dodge.GetCooldownFactor(), 1.0);
	Dodge.SetCooldownFactor(-1.0);
	TestEqual(TEXT("Negative factor is clamped"), Dodge.GetCooldownFactor(), 0.0);
	Dodge.SetCooldownFactor(NAN);
	TestEqual(TEXT("NaN factor is ignored"), Dodge.GetCooldownFactor(), 1.0);

	Dodge.TryStart(Ahead, 40, Events);
	Dodge.Reset();
	TestEqual(TEXT("Reset gives ready"), Dodge.GetPhase(), EDodgePhase::Ready);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
