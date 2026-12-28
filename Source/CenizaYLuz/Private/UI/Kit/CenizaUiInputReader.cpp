#include "CenizaUiInputReader.h"

#include "Framework/Application/SlateApplication.h"

#include "CenizaSettingsSubsystem.h"
#include "CenizaTextSubsystem.h"

#include "CenizaUiStack.h"
#include "SCenizaPage.h"

using Ceniza::EUiCommand;

namespace
{
	/** The engine also sends the sticks as keys; the menus read the sticks themselves. */
	bool IsStickAsKey(const FKey& Key)
	{
		return Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_LeftStick_Down || Key == EKeys::Gamepad_LeftStick_Left ||
			   Key == EKeys::Gamepad_LeftStick_Right || Key == EKeys::Gamepad_RightStick_Up || Key == EKeys::Gamepad_RightStick_Down ||
			   Key == EKeys::Gamepad_RightStick_Left || Key == EKeys::Gamepad_RightStick_Right;
	}

	/** Somebody is writing (the development console): the menu leaves the keyboard alone. */
	bool IsTyping(const FSlateApplication& SlateApp)
	{
		const TSharedPtr<SWidget> Focused = SlateApp.GetKeyboardFocusedWidget();
		static const FName Editable(TEXT("SEditableText"));
		return Focused.IsValid() && Focused->GetType() == Editable;
	}
} // namespace

FCenizaUiInputReader::FCenizaUiInputReader(const TSharedRef<FCenizaUiDevice>& InDevice, const TSharedRef<FCenizaUiStack>& InStack,
	UCenizaTextSubsystem* InTexts, UCenizaSettingsSubsystem* InSettings)
	: Device(InDevice), Stack(InStack), Texts(InTexts), Settings(InSettings)
{
}

void FCenizaUiInputReader::Report(bool bChanged)
{
	if (UCenizaTextSubsystem* Table = Texts.Get())
	{
		Table->SetUsingGamepad(Device->Get() == Ceniza::EUiDevice::Gamepad);
	}
	if (bChanged)
	{
		Device->OnChanged.Broadcast();
	}
}

EUiCommand FCenizaUiInputReader::GetCommand(const FKeyEvent& Event) const
{
	static const Ceniza::FInputBindings Defaults = Ceniza::MakeDefaultBindings();
	const UCenizaSettingsSubsystem* Current = Settings.Get();
	return Ceniza::GetUiCommand(
		Event.GetKey().GetFName().ToString(), Current ? Current->GetSettings().Bindings : Defaults, Event.IsShiftDown());
}

void FCenizaUiInputReader::Send(EUiCommand Command)
{
	if (const TSharedPtr<SCenizaPage> Page = Stack->GetTop())
	{
		Page->Handle(Command);
	}
}

void FCenizaUiInputReader::Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor)
{
	const TSharedPtr<SCenizaPage> Page = Stack->GetTop();
	if (!Page.IsValid() || IsTyping(SlateApp))
	{
		Repeat.Reset();
		return;
	}
	// A window in the background never gets the release of a key.
	if (!SlateApp.IsActive())
	{
		Repeat.Reset();
	}
	const EUiCommand Due = Repeat.Poll(SlateApp.GetCurrentTime());
	if (Due != EUiCommand::None)
	{
		Page->Handle(Due);
	}
	Page->EnsureFocus();
}

bool FCenizaUiInputReader::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (IsStickAsKey(Key))
	{
		return (Gate && Gate(false)) || !Stack->IsEmpty();
	}
	const EUiCommand Command = GetCommand(InKeyEvent);
	Report(Device->State.OnKey(Key.IsGamepadKey(), Ceniza::IsRepeatingCommand(Command), SlateApp.GetCursorPos()));
	// Window shortcuts (Alt+F4, Alt+Enter) are never held back.
	if (!InKeyEvent.IsAltDown() && Gate && Gate(!InKeyEvent.IsRepeat()))
	{
		return true;
	}

	if (InKeyEvent.IsRepeat() && Used.Contains(Key))
	{
		return true;
	}
	const auto Use = [this, &Key]()
	{
		Used.AddUnique(Key);
		return true;
	};
	if (OnKeyDown && OnKeyDown(InKeyEvent))
	{
		return Use();
	}
	if (Stack->IsEmpty())
	{
		return false;
	}
	const TSharedPtr<SCenizaPage> Top = Stack->GetTop();
	if (Top.IsValid() && Top->TakesAnyKey() && !IsTyping(SlateApp))
	{
		// Consumed: the key that dismisses the screen does nothing on the one behind.
		if (!InKeyEvent.IsRepeat())
		{
			Top->Handle(EUiCommand::Confirm);
		}
		return Use();
	}
	if (Top.IsValid() && !IsTyping(SlateApp) && Top->HandleKey(InKeyEvent))
	{
		return Use();
	}
	if (Command == EUiCommand::None || IsTyping(SlateApp))
	{
		return false;
	}
	// The system's repeats are dropped: a held direction repeats at the menu's own pace.
	if (!InKeyEvent.IsRepeat())
	{
		Repeat.Press(Command, SlateApp.GetCurrentTime());
		Send(Command);
	}
	return Use();
}

bool FCenizaUiInputReader::HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
	const EUiCommand Command = GetCommand(InKeyEvent);
	Used.Remove(InKeyEvent.GetKey());
	Repeat.Release(Command);
	if (const TSharedPtr<SCenizaPage> Page = Stack->GetTop())
	{
		if (Command == EUiCommand::Confirm)
		{
			Page->ReleaseConfirm();
		}
		if (Command != EUiCommand::None)
		{
			Page->HandleRelease(Command);
		}
	}
	// Releases always go on: the game must not think a key is still down.
	return false;
}

void FCenizaUiInputReader::SetStick(EUiCommand& Held, EUiCommand Command, double Now)
{
	if (Command == Held)
	{
		return;
	}
	Repeat.Release(Held);
	Held = Command;
	if (Command != EUiCommand::None)
	{
		Repeat.Press(Command, Now);
		Send(Command);
	}
}

bool FCenizaUiInputReader::HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent)
{
	const FKey Key = InAnalogInputEvent.GetKey();
	const float Value = InAnalogInputEvent.GetAnalogValue();
	Report(Device->State.OnAnalog(Value, SlateApp.GetCursorPos()));
	if (Gate && Gate(false))
	{
		return true;
	}
	if (Stack->IsEmpty())
	{
		return false;
	}
	const double Now = SlateApp.GetCurrentTime();
	if (Key == EKeys::Gamepad_LeftX || Key == EKeys::Gamepad_LeftY)
	{
		(Key == EKeys::Gamepad_LeftX ? LeftX : LeftY) = Value;
		SetStick(LeftStick, Ceniza::GetStickCommand(LeftX, LeftY), Now);
		return true;
	}
	if (Key == EKeys::Gamepad_RightY)
	{
		const EUiCommand Direction = Ceniza::GetStickCommand(0.0f, Value);
		SetStick(RightStick,
			Direction == EUiCommand::Up ? EUiCommand::PageUp : (Direction == EUiCommand::Down ? EUiCommand::PageDown : EUiCommand::None),
			Now);
		return true;
	}
	if (Key == EKeys::Gamepad_RightX)
	{
		if (const TSharedPtr<SCenizaPage> Page = Stack->GetTop())
		{
			Page->HandleLook(FMath::Abs(Value) >= Ceniza::UiAnalogThreshold ? Value : 0.0f);
		}
		return true;
	}
	return false;
}

bool FCenizaUiInputReader::HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	Report(Device->State.OnMouseMoved(MouseEvent.GetScreenSpacePosition()));
	return false;
}

bool FCenizaUiInputReader::HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	Report(Device->State.OnMouseButton(MouseEvent.GetScreenSpacePosition()));
	return (Gate && Gate(true)) || UseMouseButton(MouseEvent.GetEffectingButton());
}

bool FCenizaUiInputReader::HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	return (Gate && Gate(true)) || UseMouseButton(MouseEvent.GetEffectingButton());
}

bool FCenizaUiInputReader::UseMouseButton(const FKey& Button) const
{
	const TSharedPtr<SCenizaPage> Page = Stack->GetTop();
	return Page.IsValid() && Page->HandleMouseButton(Button);
}

bool FCenizaUiInputReader::HandleMouseWheelOrGestureEvent(
	FSlateApplication& SlateApp, const FPointerEvent& InWheelEvent, const FPointerEvent* InGestureEvent)
{
	Report(Device->State.OnMouseButton(InWheelEvent.GetScreenSpacePosition()));
	return Gate && Gate(false);
}
