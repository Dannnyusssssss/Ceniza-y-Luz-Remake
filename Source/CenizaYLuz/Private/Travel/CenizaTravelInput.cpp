#include "CenizaTravelInput.h"

#include "InputCoreTypes.h"

void FCenizaTravelInput::Note(bool bGamepad, bool bMouse)
{
	const FVector2D Nowhere = FVector2D::ZeroVector;
	const bool bChanged = bMouse ? Device->State.OnMouseButton(Nowhere) : Device->State.OnKey(bGamepad, true, Nowhere);
	if (bChanged)
	{
		Device->OnChanged.Broadcast();
	}
}

bool FCenizaTravelInput::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& Event)
{
	// Alt with another key belongs to the window (close, full screen).
	if (Event.IsAltDown())
	{
		return false;
	}
	const FKey Key = Event.GetKey();
	Note(Key.IsGamepadKey(), false);
	const bool bConfirm = Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom;
	if (bConfirm && !Event.IsRepeat() && OnConfirm)
	{
		OnConfirm();
	}
	return true;
}

bool FCenizaTravelInput::HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& Event)
{
	Note(false, true);
	if (Event.GetEffectingButton() == EKeys::LeftMouseButton && OnConfirm)
	{
		OnConfirm();
	}
	return true;
}

bool FCenizaTravelInput::HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& Event)
{
	return true;
}

bool FCenizaTravelInput::HandleMouseWheelOrGestureEvent(
	FSlateApplication& SlateApp, const FPointerEvent& Wheel, const FPointerEvent* Gesture)
{
	return true;
}
