#include "CenizaCombo.h"
#include "CenizaFixedStep.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	struct FComboRun
	{
		FCombo Combo;
		FComboParams Params = CenizaTest::ComboParams();
		TArray<FLogicEvent> Events;
		int64 StepIndex = 0;
		int32 HitWindowSteps = 0;

		void Step(bool bPress = false, bool bCanAct = true)
		{
			if (bPress)
			{
				Combo.Press();
			}
			Combo.Advance(FixedStepSeconds, Params, bCanAct, ++StepIndex, Events);
			HitWindowSteps += Combo.IsHitWindowOpen() ? 1 : 0;
		}

		void Steps(int32 Count, bool bCanAct = true)
		{
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Step(false, bCanAct);
			}
		}

		int32 CountStarted() const
		{
			int32 Count = 0;
			for (const FLogicEvent& Event : Events)
			{
				Count += Event.Type == ELogicEventType::ComboStepStarted ? 1 : 0;
			}
			return Count;
		}
	};
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FComboSingleSwingTest, "CenizaYLuz.Logic.Combo.SingleSwing", CENIZA_LOGIC_TEST_FLAGS)
bool FComboSingleSwingTest::RunTest(const FString& Parameters)
{
	FComboRun Run;
	TestEqual(TEXT("Idle at the start"), Run.Combo.GetPhase(), EComboPhase::Idle);
	Run.Steps(10);
	TestEqual(TEXT("Nothing starts without a press"), Run.CountStarted(), 0);

	Run.Step(true);
	TestEqual(TEXT("Attacking"), Run.Combo.GetPhase(), EComboPhase::Attacking);
	TestEqual(TEXT("First swing"), Run.Combo.GetStepIndex(), 0);
	TestEqual(TEXT("Swing id 1"), Run.Combo.GetSwingId(), 1);
	TestEqual(TEXT("One start event"), Run.CountStarted(), 1);
	TestEqual(TEXT("It carries the swing number"), Run.Events.Last().Value, 1.0f);
	TestEqual(TEXT("And the step"), Run.Events.Last().Step, static_cast<int64>(Run.StepIndex));

	Run.Steps(20);
	TestEqual(TEXT("Still swinging at 0.35 s"), Run.Combo.GetPhase(), EComboPhase::Attacking);
	Run.Steps(7);
	TestEqual(TEXT("In recovery after 0.42 s"), Run.Combo.GetPhase(), EComboPhase::Recovery);
	TestTrue(TEXT("A swing that ends is a busy combo"), Run.Combo.IsBusy());
	Run.Steps(12);
	TestEqual(TEXT("Idle again after the recovery"), Run.Combo.GetPhase(), EComboPhase::Idle);
	TestEqual(TEXT("No second swing"), Run.CountStarted(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FComboHitWindowTest, "CenizaYLuz.Logic.Combo.HitWindow", CENIZA_LOGIC_TEST_FLAGS)
bool FComboHitWindowTest::RunTest(const FString& Parameters)
{
	FComboRun Run;
	Run.Step(true);
	TestFalse(TEXT("Closed at the start of the swing"), Run.Combo.IsHitWindowOpen());
	Run.Steps(3);
	TestFalse(TEXT("Closed at 0.05 s"), Run.Combo.IsHitWindowOpen());
	// 0.10 s to 0.22 s is 7 to 8 logic steps.
	Run.Steps(7);
	TestTrue(TEXT("Open at about 0.17 s"), Run.Combo.IsHitWindowOpen());
	Run.Steps(10);
	TestFalse(TEXT("Closed at about 0.33 s"), Run.Combo.IsHitWindowOpen());
	TestTrue(TEXT("The window lasted about 0.12 s (7 to 9 steps)"), Run.HitWindowSteps >= 7 && Run.HitWindowSteps <= 9);

	// A window shorter than one logic step is still seen once.
	FComboRun Short;
	Short.Params.Steps[0].HitFrom = 0.100;
	Short.Params.Steps[0].HitTo = 0.105;
	Short.Step(true);
	Short.Steps(30);
	TestEqual(TEXT("A very short window opens for one step"), Short.HitWindowSteps, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FComboChainTest, "CenizaYLuz.Logic.Combo.ThreeHitChain", CENIZA_LOGIC_TEST_FLAGS)
bool FComboChainTest::RunTest(const FString& Parameters)
{
	FComboRun Run;
	Run.Step(true);
	Run.Steps(14);
	Run.Step(true);
	TestEqual(TEXT("Still the first swing when the second press lands"), Run.Combo.GetStepIndex(), 0);
	Run.Steps(14);
	TestEqual(TEXT("The second swing began"), Run.Combo.GetStepIndex(), 1);
	TestEqual(TEXT("Swing id 2"), Run.Combo.GetSwingId(), 2);
	TestEqual(TEXT("Never left the attack between swings"), Run.Combo.GetPhase(), EComboPhase::Attacking);

	Run.Steps(10);
	Run.Step(true);
	Run.Steps(20);
	TestEqual(TEXT("The third swing began"), Run.Combo.GetStepIndex(), 2);
	TestEqual(TEXT("Swing id 3"), Run.Combo.GetSwingId(), 3);

	// The third swing cannot chain: it ends in the recovery however hard the player mashes.
	for (int32 Index = 0; Index < 5; ++Index)
	{
		Run.Step(true);
	}
	TestEqual(TEXT("Three start events so far"), Run.CountStarted(), 3);
	Run.Steps(35);
	TestEqual(TEXT("Back to idle after the third swing"), Run.Combo.GetPhase() == EComboPhase::Attacking, false);
	TestEqual(TEXT("The events carry swing numbers 1, 2, 3"), Run.Events[0].Value + Run.Events[1].Value + Run.Events[2].Value, 6.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FComboBufferTest, "CenizaYLuz.Logic.Combo.InputBuffer", CENIZA_LOGIC_TEST_FLAGS)
bool FComboBufferTest::RunTest(const FString& Parameters)
{
	// Chains the first two swings with two presses: afterwards the third swing is on, about 0.08 s into it.
	const auto ToThirdSwing = [](FComboRun& Run)
	{
		Run.Step(true);
		Run.Steps(14);
		Run.Step(true);
		Run.Steps(25);
		Run.Step(true);
		Run.Steps(14);
	};

	// A press made late in the third swing starts a new combo after the recovery (it is still inside the buffer).
	FComboRun Late;
	ToThirdSwing(Late);
	TestEqual(TEXT("Third swing on"), Late.Combo.GetSwingId(), 3);
	Late.Steps(28);
	Late.Step(true);
	Late.Steps(60);
	TestEqual(TEXT("A press at the end of the third swing starts a new combo"), Late.Combo.GetSwingId(), 4);
	TestEqual(TEXT("Back at the first swing"), Late.Combo.GetStepIndex(), 0);

	// An early press in the third swing is too old by the time the recovery ends.
	FComboRun Early;
	ToThirdSwing(Early);
	Early.Step(true);
	Early.Steps(90);
	TestEqual(TEXT("An old press does not start anything"), Early.Combo.GetSwingId(), 3);
	TestEqual(TEXT("Idle"), Early.Combo.GetPhase(), EComboPhase::Idle);

	// With the character busy (rolling) the press waits; it expires after the buffer.
	FComboRun Wait;
	Wait.Step(true, false);
	Wait.Steps(5, false);
	Wait.Step(false, true);
	TestEqual(TEXT("The swing starts when the character is free"), Wait.Combo.GetSwingId(), 1);

	FComboRun Expired;
	Expired.Step(true, false);
	Expired.Steps(20, false);
	Expired.Step(false, true);
	TestEqual(TEXT("A press older than the buffer is lost"), Expired.Combo.GetSwingId(), 0);

	// A press before the chain window (and before the buffer reaches into it) does not chain.
	FComboRun Window;
	Window.Params.Steps[0].ChainFrom = 0.4;
	Window.Params.InputBuffer = 0.1;
	Window.Step(true);
	Window.Steps(6);
	Window.Step(true);
	Window.Steps(40);
	TestEqual(TEXT("Too early for the window: no chain"), Window.Combo.GetSwingId(), 1);
	FComboRun InWindow;
	InWindow.Params.Steps[0].ChainFrom = 0.4;
	InWindow.Params.InputBuffer = 0.1;
	InWindow.Step(true);
	InWindow.Steps(22);
	InWindow.Step(true);
	InWindow.Steps(10);
	TestEqual(TEXT("Inside the window: chains"), InWindow.Combo.GetSwingId(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FComboDodgeCancelTest, "CenizaYLuz.Logic.Combo.DodgeCancelAndLunge", CENIZA_LOGIC_TEST_FLAGS)
bool FComboDodgeCancelTest::RunTest(const FString& Parameters)
{
	FComboRun Run;
	TestEqual(TEXT("No lunge when idle"), Run.Combo.GetLungeSpeed(Run.Params), 0.0);
	Run.Step(true);
	TestEqual(TEXT("The lunge starts at full speed"), Run.Combo.GetLungeSpeed(Run.Params), 250.0, 1e-6);
	Run.Steps(6);
	const double Mid = Run.Combo.GetLungeSpeed(Run.Params);
	TestTrue(TEXT("The lunge fades"), Mid > 0.0 && Mid < 250.0);

	TestFalse(TEXT("A roll cannot cut the swing while the blade is still on its way"), Run.Combo.CanCancelIntoDodge(Run.Params));
	Run.Steps(10);
	TestTrue(TEXT("The blade is done at 0.28 s"), Run.Combo.CanCancelIntoDodge(Run.Params));
	TestEqual(TEXT("No lunge after the hit window"), Run.Combo.GetLungeSpeed(Run.Params), 0.0);

	Run.Combo.CancelForDodge();
	TestEqual(TEXT("The roll ends the combo"), Run.Combo.GetPhase(), EComboPhase::Idle);
	TestFalse(TEXT("Nothing is left pending"), Run.Combo.IsHitWindowOpen());
	Run.Steps(30);
	TestEqual(TEXT("The cancelled swing does not come back"), Run.Combo.GetSwingId(), 1);

	// The recovery can be cancelled too.
	FComboRun Recovering;
	Recovering.Step(true);
	Recovering.Steps(27);
	TestEqual(TEXT("In recovery"), Recovering.Combo.GetPhase(), EComboPhase::Recovery);
	TestTrue(TEXT("The recovery can be cut by a roll"), Recovering.Combo.CanCancelIntoDodge(Recovering.Params));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
