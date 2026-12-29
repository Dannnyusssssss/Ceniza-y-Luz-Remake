#include "CenizaHudRules.h"
#include "CenizaPanelRules.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChargePipsShownTest, "CenizaYLuz.Logic.Hud.ChargeDiamonds", CENIZA_LOGIC_TEST_FLAGS)
bool FChargePipsShownTest::RunTest(const FString& Parameters)
{
	const FChargePips Unknown = GetChargePips(false, 3, 3, true);
	TestEqual(TEXT("None before the Pulse is learnt"), Unknown.Count, 0);
	TestFalse(TEXT("Nor anything spent"), Unknown.bSpent);

	const FChargePips Full = GetChargePips(true, 3, 3, false);
	TestEqual(TEXT("Three diamonds"), Full.Count, 3);
	TestEqual(TEXT("All whole"), Full.Filled, 3);

	const FChargePips Amulet = GetChargePips(true, 4, 4, true);
	TestEqual(TEXT("Four with the amulet"), Amulet.Count, 4);
	TestEqual(TEXT("All four whole"), Amulet.Filled, 4);

	const FChargePips Half = GetChargePips(true, 1, 3, true);
	TestEqual(TEXT("One whole"), Half.Filled, 1);
	TestEqual(TEXT("The others are still there, as outlines"), Half.Count, 3);
	TestFalse(TEXT("Not spent yet"), Half.bSpent);

	TestTrue(TEXT("None left in a fight"), GetChargePips(true, 0, 3, true).bSpent);
	// Out of a fight the Pulse is free: nothing is ever missing.
	TestFalse(TEXT("No 'no charges' out of a fight"), GetChargePips(true, 0, 3, false).bSpent);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChargePipsBoundsTest, "CenizaYLuz.Logic.Hud.ChargeDiamondsStayInBounds", CENIZA_LOGIC_TEST_FLAGS)
bool FChargePipsBoundsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Never a row without end"), GetChargePips(true, 500, 500, true).Count, MaxChargePips);
	TestEqual(TEXT("Nor fewer than none"), GetChargePips(true, 1, -2, true).Count, 0);
	TestEqual(TEXT("No more whole than drawn"), GetChargePips(true, 9, 3, true).Filled, 3);
	TestEqual(TEXT("Nor fewer than none whole"), GetChargePips(true, -1, 3, true).Filled, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDryShotPulseTest, "CenizaYLuz.Logic.Hud.DryShotPulsesOnce", CENIZA_LOGIC_TEST_FLAGS)
bool FDryShotPulseTest::RunTest(const FString& Parameters)
{
	const FHudTiming Timing;
	FDryShotCue Cue;
	TestEqual(TEXT("What was counted before the first look is nothing"), Cue.Update(4, 10.0, false), 0.0f);
	TestEqual(TEXT("No shot, no pulse"), Cue.Update(4, 10.1, false), 0.0f);
	TestEqual(TEXT("A dry shot starts it"), Cue.Update(5, 11.0, false), 0.0f);
	TestTrue(TEXT("It swells"), Cue.Update(5, 11.0 + Timing.DryShotPulse * 0.5, false) > 0.99f);
	TestTrue(TEXT("And goes down"), Cue.Update(5, 11.0 + Timing.DryShotPulse * 0.9, false) < 0.5f);
	TestEqual(TEXT("Over"), Cue.Update(5, 11.0 + Timing.DryShotPulse + 0.01, false), 0.0f);
	TestEqual(TEXT("It does not come back by itself"), Cue.Update(5, 20.0, false), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDryShotStillTest, "CenizaYLuz.Logic.Hud.DryShotHeldStill", CENIZA_LOGIC_TEST_FLAGS)
bool FDryShotStillTest::RunTest(const FString& Parameters)
{
	const FHudTiming Timing;
	FDryShotCue Cue;
	Cue.Update(0, 1.0, true);
	TestEqual(TEXT("Held from the first moment"), Cue.Update(1, 2.0, true), 1.0f);
	TestEqual(TEXT("The same half way"), Cue.Update(1, 2.0 + Timing.DryShotPulse * 0.5, true), 1.0f);
	TestEqual(TEXT("The same near the end"), Cue.Update(1, 2.0 + Timing.DryShotPulse * 0.9, true), 1.0f);
	TestEqual(TEXT("Then gone"), Cue.Update(1, 2.0 + Timing.DryShotPulse + 0.01, true), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDryShotRateTest, "CenizaYLuz.Logic.Hud.DryShotNeverOverTwoASecond", CENIZA_LOGIC_TEST_FLAGS)
bool FDryShotRateTest::RunTest(const FString& Parameters)
{
	FDryShotCue Cue;
	Cue.Update(0, 0.0, false);
	// The button hammered twenty times a second for three seconds, looked at sixty times a second.
	uint32 Asked = 0;
	int32 Starts = 0;
	bool bUp = false;
	for (int32 Frame = 1; Frame <= 180; ++Frame)
	{
		Asked += Frame % 3 == 0 ? 1 : 0;
		const float Strength = Cue.Update(Asked, Frame / 60.0, false);
		const bool bNow = Strength > 0.0f;
		Starts += bNow && !bUp ? 1 : 0;
		bUp = bNow;
	}
	TestTrue(TEXT("Some pulses"), Starts >= 3);
	TestTrue(TEXT("At most two a second"), Starts <= 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDryShotNewCharacterTest, "CenizaYLuz.Logic.Hud.DryShotCountStartingOver", CENIZA_LOGIC_TEST_FLAGS)
bool FDryShotNewCharacterTest::RunTest(const FString& Parameters)
{
	FDryShotCue Cue;
	Cue.Update(7, 1.0, false);
	TestEqual(TEXT("A count that went back is no shot"), Cue.Update(0, 2.0, false), 0.0f);
	TestEqual(TEXT("Nor after it"), Cue.Update(0, 2.2, false), 0.0f);
	Cue.Update(1, 3.0, false);
	TestTrue(TEXT("The next one is"), Cue.Update(1, 3.2, false) > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGearActionTest, "CenizaYLuz.Logic.Panels.WhatConfirmDoesWithATalisman", CENIZA_LOGIC_TEST_FLAGS)
bool FGearActionTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("A free slot"), GetTalismanAction(false, 0, 2) == EGearAction::Equip);
	TestTrue(TEXT("The second one"), GetTalismanAction(false, 1, 2) == EGearAction::Equip);
	TestTrue(TEXT("Both taken: which one?"), GetTalismanAction(false, 2, 2) == EGearAction::ChooseSlot);
	TestTrue(TEXT("A worn one comes off"), GetTalismanAction(true, 2, 2) == EGearAction::Unequip);
	TestTrue(TEXT("Also with room left"), GetTalismanAction(true, 1, 2) == EGearAction::Unequip);
	TestTrue(TEXT("No slots, nothing to do"), GetTalismanAction(false, 0, 0) == EGearAction::None);

	TestTrue(TEXT("A filled slot takes its talisman off"), GetSlotAction(0, 1) == EGearAction::Unequip);
	TestTrue(TEXT("An empty slot does nothing"), GetSlotAction(1, 1) == EGearAction::None);
	TestTrue(TEXT("No slot"), GetSlotAction(-1, 2) == EGearAction::None);

	TestTrue(TEXT("Says equip"), GetGearConfirmHint(EGearAction::Equip) == EConfirmHint::Equip);
	TestTrue(TEXT("Says take off"), GetGearConfirmHint(EGearAction::Unequip) == EConfirmHint::Unequip);
	TestTrue(TEXT("Says replace"), GetGearConfirmHint(EGearAction::ChooseSlot) == EConfirmHint::Replace);
	TestTrue(TEXT("Says nothing"), GetGearConfirmHint(EGearAction::None) == EConfirmHint::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGearSlotFocusTest, "CenizaYLuz.Logic.Panels.FocusAcrossTheSlots", CENIZA_LOGIC_TEST_FLAGS)
bool FGearSlotFocusTest::RunTest(const FString& Parameters)
{
	// Two slots (0, 1), seven cells (2 to 8) in five columns and the way out (9).
	TestEqual(TEXT("Right to the second slot"), StepGear(0, 2, 7, 5, 1, 0), 1);
	TestEqual(TEXT("No further"), StepGear(1, 2, 7, 5, 1, 0), 1);
	TestEqual(TEXT("Left to the first"), StepGear(1, 2, 7, 5, -1, 0), 0);
	TestEqual(TEXT("No further left"), StepGear(0, 2, 7, 5, -1, 0), 0);
	TestEqual(TEXT("Nothing over the slots"), StepGear(1, 2, 7, 5, 0, -1), 1);
	TestEqual(TEXT("Down from the first slot"), StepGear(0, 2, 7, 5, 0, 1), 2);
	TestEqual(TEXT("Down from the second slot"), StepGear(1, 2, 7, 5, 0, 1), 5);
	TestEqual(TEXT("And back up"), StepGear(5, 2, 7, 5, 0, -1), 1);
	TestEqual(TEXT("A grid shorter than the second slot"), StepGear(1, 2, 2, 5, 0, 1), 3);
	TestEqual(TEXT("An empty grid: down to the way out"), StepGear(0, 2, 0, 5, 0, 1), 2);
	TestEqual(TEXT("And up to the last slot"), StepGear(2, 2, 0, 5, 0, -1), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGearGridFocusTest, "CenizaYLuz.Logic.Panels.FocusInTheGridUnderTheSlots", CENIZA_LOGIC_TEST_FLAGS)
bool FGearGridFocusTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Along a row"), StepGear(2, 2, 7, 5, 1, 0), 3);
	TestEqual(TEXT("Not over its end"), StepGear(6, 2, 7, 5, 1, 0), 6);
	TestEqual(TEXT("Down to the shorter row"), StepGear(6, 2, 7, 5, 0, 1), 8);
	TestEqual(TEXT("Up from the second row stays in the grid"), StepGear(7, 2, 7, 5, 0, -1), 2);
	TestEqual(TEXT("Down from the last row: the way out"), StepGear(8, 2, 7, 5, 0, 1), 9);
	TestEqual(TEXT("Up from the way out: the last cell"), StepGear(9, 2, 7, 5, 0, -1), 8);
	TestEqual(TEXT("Nothing beside the way out"), StepGear(9, 2, 7, 5, 1, 0), 9);
	TestEqual(TEXT("Nothing under it"), StepGear(9, 2, 7, 5, 0, 1), 9);
	TestEqual(TEXT("Three columns: the right one goes to the second slot"), StepGear(4, 2, 7, 3, 0, -1), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGearNoSlotsTest, "CenizaYLuz.Logic.Panels.WithoutSlotsItIsTheGrid", CENIZA_LOGIC_TEST_FLAGS)
bool FGearNoSlotsTest::RunTest(const FString& Parameters)
{
	constexpr int32 Items = 7;
	constexpr int32 Columns = 5;
	const FIntPoint Moves[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
	for (int32 Index = 0; Index < Items; ++Index)
	{
		for (const FIntPoint& Move : Moves)
		{
			TestEqual(FString::Printf(TEXT("Cell %d, move %d %d"), Index, Move.X, Move.Y),
				StepGear(Index, 0, Items, Columns, Move.X, Move.Y), StepGrid(Index, Items, Columns, Move.X, Move.Y));
		}
	}
	TestEqual(TEXT("Up from the way out"), StepGear(Items, 0, Items, Columns, 0, -1), Items - 1);
	TestEqual(TEXT("An empty tab keeps the way out"), StepGear(0, 0, 0, Columns, 0, -1), 0);
	return true;
}

#endif
