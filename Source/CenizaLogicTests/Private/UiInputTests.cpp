#include "CenizaTestFlags.h"
#include "CenizaUiGlyph.h"
#include "CenizaUiInput.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	int32 Value(EUiCommand Command)
	{
		return static_cast<int32>(Command);
	}

	int32 Value(EUiDevice Device)
	{
		return static_cast<int32>(Device);
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUiCommandTest, "CenizaYLuz.Logic.Ui.Command", CENIZA_LOGIC_TEST_FLAGS)
bool FUiCommandTest::RunTest(const FString& Parameters)
{
	FInputBindings Bindings = MakeDefaultBindings();
	const auto Command = [&Bindings](const TCHAR* Key, bool bShift = false) { return Value(GetUiCommand(Key, Bindings, bShift)); };

	TestEqual(TEXT("Arrow"), Command(TEXT("Up")), Value(EUiCommand::Up));
	TestEqual(TEXT("D-pad"), Command(TEXT("Gamepad_DPad_Left")), Value(EUiCommand::Left));
	TestEqual(TEXT("Default movement key"), Command(TEXT("S")), Value(EUiCommand::Down));
	TestEqual(TEXT("Tab"), Command(TEXT("Tab")), Value(EUiCommand::Next));
	TestEqual(TEXT("Shift+Tab"), Command(TEXT("Tab"), true), Value(EUiCommand::Previous));
	TestEqual(TEXT("Enter"), Command(TEXT("Enter")), Value(EUiCommand::Confirm));
	TestEqual(TEXT("A"), Command(TEXT("Gamepad_FaceButton_Bottom")), Value(EUiCommand::Confirm));
	TestEqual(TEXT("B"), Command(TEXT("Gamepad_FaceButton_Right")), Value(EUiCommand::Back));
	TestEqual(TEXT("Escape"), Command(TEXT("Escape")), Value(EUiCommand::Back));
	TestEqual(TEXT("Q"), Command(TEXT("Q")), Value(EUiCommand::TabPrevious));
	TestEqual(TEXT("RB"), Command(TEXT("Gamepad_RightShoulder")), Value(EUiCommand::TabNext));
	TestEqual(TEXT("A key with no meaning"), Command(TEXT("Z")), Value(EUiCommand::None));
	TestEqual(TEXT("No key"), Command(TEXT("")), Value(EUiCommand::None));

	// The player moves with E now: it moves the focus instead of changing tab, and S no longer does anything.
	Bindings.GetMutable(EGameAction::MoveForward).Slots[0] = TEXT("E");
	Bindings.GetMutable(EGameAction::MoveBack).Slots[0] = TEXT("D");
	TestEqual(TEXT("A rebound movement key wins over the tab letter"), Command(TEXT("E")), Value(EUiCommand::Up));
	TestEqual(TEXT("The rebound key moves down"), Command(TEXT("D")), Value(EUiCommand::Down));
	TestEqual(TEXT("The old key no longer does"), Command(TEXT("S")), Value(EUiCommand::None));
	// Arrows stay whatever the bindings say.
	TestEqual(TEXT("Arrows are fixed"), Command(TEXT("Down")), Value(EUiCommand::Down));

	TestTrue(TEXT("Directions repeat"), IsRepeatingCommand(EUiCommand::Down));
	TestFalse(TEXT("Confirm never repeats"), IsRepeatingCommand(EUiCommand::Confirm));
	TestFalse(TEXT("Back never repeats"), IsRepeatingCommand(EUiCommand::Back));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUiDeviceTest, "CenizaYLuz.Logic.Ui.Device", CENIZA_LOGIC_TEST_FLAGS)
bool FUiDeviceTest::RunTest(const FString& Parameters)
{
	FUiDeviceState State;
	TestEqual(TEXT("Keyboard at first"), Value(State.Get()), Value(EUiDevice::Keyboard));
	TestTrue(TEXT("Cursor shown at first"), State.IsCursorShown());

	TestFalse(TEXT("The first mouse position only marks where it is"), State.OnMouseMoved(FVector2D(100.0, 100.0)));
	TestFalse(TEXT("Three pixels are not enough"), State.OnMouseMoved(FVector2D(103.0, 100.0)));
	TestTrue(TEXT("Four pixels are"), State.OnMouseMoved(FVector2D(104.0, 100.0)));
	TestEqual(TEXT("Mouse"), Value(State.Get()), Value(EUiDevice::Mouse));

	TestTrue(TEXT("An arrow takes over"), State.OnKey(false, true, FVector2D(200.0, 200.0)));
	TestEqual(TEXT("Keyboard"), Value(State.Get()), Value(EUiDevice::Keyboard));
	TestFalse(TEXT("Arrows hide the cursor"), State.IsCursorShown());
	TestFalse(TEXT("The pointer resting under a moving list changes nothing"), State.OnMouseMoved(FVector2D(200.0, 200.0)));
	TestFalse(TEXT("A tremor changes nothing"), State.OnMouseMoved(FVector2D(202.0, 201.0)));
	TestTrue(TEXT("A real movement brings the mouse back"), State.OnMouseMoved(FVector2D(203.0, 203.0)));
	TestTrue(TEXT("And the cursor"), State.IsCursorShown());

	State.OnKey(false, false, FVector2D(203.0, 203.0));
	TestTrue(TEXT("Enter keeps the cursor"), State.IsCursorShown());

	TestFalse(TEXT("A stick below the threshold is ignored"), State.OnAnalog(0.24f, FVector2D::ZeroVector));
	TestTrue(TEXT("A stick past it is the gamepad"), State.OnAnalog(-0.26f, FVector2D::ZeroVector));
	TestEqual(TEXT("Gamepad"), Value(State.Get()), Value(EUiDevice::Gamepad));
	TestFalse(TEXT("The gamepad hides the cursor"), State.IsCursorShown());
	TestFalse(TEXT("The same device again changes nothing"), State.OnKey(true, true, FVector2D::ZeroVector));

	TestTrue(TEXT("A click is the mouse, without moving"), State.OnMouseButton(FVector2D::ZeroVector));
	TestEqual(TEXT("Mouse after the click"), Value(State.Get()), Value(EUiDevice::Mouse));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUiRepeatTest, "CenizaYLuz.Logic.Ui.Repeat", CENIZA_LOGIC_TEST_FLAGS)
bool FUiRepeatTest::RunTest(const FString& Parameters)
{
	FUiRepeat Repeat;
	Repeat.Press(EUiCommand::Down, 10.0);
	TestEqual(TEXT("Nothing before the delay"), Value(Repeat.Poll(10.39)), Value(EUiCommand::None));
	TestEqual(TEXT("First repeat at 0.40 s"), Value(Repeat.Poll(10.401)), Value(EUiCommand::Down));
	TestEqual(TEXT("Nothing before the interval"), Value(Repeat.Poll(10.50)), Value(EUiCommand::None));
	TestEqual(TEXT("Then every 0.12 s"), Value(Repeat.Poll(10.521)), Value(EUiCommand::Down));

	// A long frame fires once, not a burst.
	TestEqual(TEXT("One after a hitch"), Value(Repeat.Poll(12.0)), Value(EUiCommand::Down));
	TestEqual(TEXT("And no second one"), Value(Repeat.Poll(12.01)), Value(EUiCommand::None));

	Repeat.Release(EUiCommand::Up);
	TestEqual(TEXT("Releasing another key keeps it"), Value(Repeat.GetHeld()), Value(EUiCommand::Down));
	Repeat.Release(EUiCommand::Down);
	TestEqual(TEXT("Released"), Value(Repeat.Poll(20.0)), Value(EUiCommand::None));

	Repeat.Press(EUiCommand::Confirm, 30.0);
	TestEqual(TEXT("Confirm is never held"), Value(Repeat.GetHeld()), Value(EUiCommand::None));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUiStickAndGlyphTest, "CenizaYLuz.Logic.Ui.StickAndGlyph", CENIZA_LOGIC_TEST_FLAGS)
bool FUiStickAndGlyphTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Centred"), Value(GetStickCommand(0.0f, 0.0f)), Value(EUiCommand::None));
	TestEqual(TEXT("Below the threshold"), Value(GetStickCommand(0.2f, -0.24f)), Value(EUiCommand::None));
	TestEqual(TEXT("Up"), Value(GetStickCommand(0.1f, 0.9f)), Value(EUiCommand::Up));
	TestEqual(TEXT("Down"), Value(GetStickCommand(0.3f, -0.4f)), Value(EUiCommand::Down));
	TestEqual(TEXT("Left"), Value(GetStickCommand(-0.8f, 0.2f)), Value(EUiCommand::Left));
	TestEqual(TEXT("Right"), Value(GetStickCommand(0.26f, 0.0f)), Value(EUiCommand::Right));

	const auto Shape = [](const TCHAR* Key) { return static_cast<int32>(GetUiGlyph(Key).Shape); };
	TestEqual(TEXT("A letter is a key cap"), Shape(TEXT("E")), static_cast<int32>(EUiGlyph::KeyCap));
	TestEqual(TEXT("Mouse"), Shape(TEXT("LeftMouseButton")), static_cast<int32>(EUiGlyph::MouseLeft));
	TestEqual(TEXT("Trigger"), Shape(TEXT("Gamepad_RightTrigger")), static_cast<int32>(EUiGlyph::PadTrigger));
	TestEqual(TEXT("A button"), FString(GetUiGlyph(TEXT("Gamepad_FaceButton_Bottom")).Letters), FString(TEXT("A")));
	TestTrue(TEXT("A key cap has no fixed letters"), GetUiGlyph(TEXT("SpaceBar")).Letters == nullptr);

	// Every gamepad button the player can bind has its own drawing, except the left middle one, which shows its name.
	for (const TCHAR* Key : GetKnownKeyNames())
	{
		if (IsGamepadKey(Key) && FString(Key) != TEXT("Gamepad_Special_Left"))
		{
			TestTrue(FString::Printf(TEXT("%s has a gamepad drawing"), Key), GetUiGlyph(Key).Shape != EUiGlyph::KeyCap);
		}
	}
	return true;
}

#endif
