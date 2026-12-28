#include "CenizaUiInput.h"

namespace Ceniza
{
	namespace
	{
		struct FFixedKey
		{
			const TCHAR* Name;
			EUiCommand Command;
		};

		/** Keys that always mean the same in a menu. */
		const FFixedKey FixedKeys[] = {
			{TEXT("Up"), EUiCommand::Up},
			{TEXT("Down"), EUiCommand::Down},
			{TEXT("Left"), EUiCommand::Left},
			{TEXT("Right"), EUiCommand::Right},
			{TEXT("Gamepad_DPad_Up"), EUiCommand::Up},
			{TEXT("Gamepad_DPad_Down"), EUiCommand::Down},
			{TEXT("Gamepad_DPad_Left"), EUiCommand::Left},
			{TEXT("Gamepad_DPad_Right"), EUiCommand::Right},
			{TEXT("Enter"), EUiCommand::Confirm},
			{TEXT("SpaceBar"), EUiCommand::Confirm},
			{TEXT("Gamepad_FaceButton_Bottom"), EUiCommand::Confirm},
			{TEXT("Escape"), EUiCommand::Back},
			{TEXT("Gamepad_FaceButton_Right"), EUiCommand::Back},
			{TEXT("Gamepad_FaceButton_Left"), EUiCommand::Secondary},
			{TEXT("Gamepad_LeftShoulder"), EUiCommand::TabPrevious},
			{TEXT("Gamepad_RightShoulder"), EUiCommand::TabNext},
			{TEXT("PageUp"), EUiCommand::PageUp},
			{TEXT("PageDown"), EUiCommand::PageDown},
		};

		/** Letters with a meaning in menus, only if the player does not move with them. */
		const FFixedKey LetterKeys[] = {
			{TEXT("Q"), EUiCommand::TabPrevious},
			{TEXT("E"), EUiCommand::TabNext},
			{TEXT("F"), EUiCommand::Secondary},
		};

		struct FMoveAction
		{
			EGameAction Action;
			EUiCommand Command;
		};

		const FMoveAction MoveActions[] = {
			{EGameAction::MoveForward, EUiCommand::Up},
			{EGameAction::MoveBack, EUiCommand::Down},
			{EGameAction::MoveLeft, EUiCommand::Left},
			{EGameAction::MoveRight, EUiCommand::Right},
		};
	} // namespace

	bool IsRepeatingCommand(EUiCommand Command)
	{
		switch (Command)
		{
			case EUiCommand::Up:
			case EUiCommand::Down:
			case EUiCommand::Left:
			case EUiCommand::Right:
			case EUiCommand::Next:
			case EUiCommand::Previous:
			case EUiCommand::PageUp:
			case EUiCommand::PageDown:
				return true;
			default:
				return false;
		}
	}

	EUiCommand GetUiCommand(const FString& KeyName, const FInputBindings& Bindings, bool bShift)
	{
		if (KeyName.IsEmpty())
		{
			return EUiCommand::None;
		}
		if (KeyName == TEXT("Tab"))
		{
			return bShift ? EUiCommand::Previous : EUiCommand::Next;
		}
		for (const FFixedKey& Fixed : FixedKeys)
		{
			if (KeyName == Fixed.Name)
			{
				return Fixed.Command;
			}
		}
		for (const FMoveAction& Move : MoveActions)
		{
			for (int32 Slot = 0; Slot < KeyboardSlotCount; ++Slot)
			{
				if (Bindings.Get(Move.Action).Slots[Slot] == KeyName)
				{
					return Move.Command;
				}
			}
		}
		for (const FFixedKey& Letter : LetterKeys)
		{
			if (KeyName == Letter.Name)
			{
				return Letter.Command;
			}
		}
		return EUiCommand::None;
	}

	EUiCommand GetStickCommand(float X, float Y)
	{
		const float AbsX = FMath::Abs(X);
		const float AbsY = FMath::Abs(Y);
		if (FMath::Max(AbsX, AbsY) < UiAnalogThreshold)
		{
			return EUiCommand::None;
		}
		if (AbsY >= AbsX)
		{
			return Y > 0.0f ? EUiCommand::Up : EUiCommand::Down;
		}
		return X > 0.0f ? EUiCommand::Right : EUiCommand::Left;
	}

	bool FUiDeviceState::Set(EUiDevice NewDevice, bool bNewCursorShown, const FVector2D& Cursor)
	{
		const bool bChanged = NewDevice != Device || bNewCursorShown != bCursorShown;
		Device = NewDevice;
		bCursorShown = bNewCursorShown;
		Anchor = Cursor;
		bHasAnchor = true;
		return bChanged;
	}

	bool FUiDeviceState::OnKey(bool bGamepadKey, bool bMovesFocus, const FVector2D& Cursor)
	{
		if (bGamepadKey)
		{
			return Set(EUiDevice::Gamepad, false, Cursor);
		}
		// Enter or Escape keep the cursor as it was.
		return Set(EUiDevice::Keyboard, bCursorShown && !bMovesFocus, Cursor);
	}

	bool FUiDeviceState::OnAnalog(float Value, const FVector2D& Cursor)
	{
		if (FMath::Abs(Value) < UiAnalogThreshold)
		{
			return false;
		}
		return Set(EUiDevice::Gamepad, false, Cursor);
	}

	bool FUiDeviceState::OnMouseMoved(const FVector2D& Cursor)
	{
		if (!bHasAnchor || (Device == EUiDevice::Mouse && bCursorShown))
		{
			Anchor = Cursor;
			bHasAnchor = true;
			return false;
		}
		if (FVector2D::Distance(Cursor, Anchor) < UiMouseMoveThreshold)
		{
			return false;
		}
		return Set(EUiDevice::Mouse, true, Cursor);
	}

	bool FUiDeviceState::OnMouseButton(const FVector2D& Cursor)
	{
		return Set(EUiDevice::Mouse, true, Cursor);
	}

	void FUiRepeat::Press(EUiCommand Command, double Now)
	{
		if (!IsRepeatingCommand(Command))
		{
			return;
		}
		Held = Command;
		NextAt = Now + UiRepeatDelay;
	}

	void FUiRepeat::Release(EUiCommand Command)
	{
		if (Held == Command)
		{
			Held = EUiCommand::None;
		}
	}

	EUiCommand FUiRepeat::Poll(double Now)
	{
		if (Held == EUiCommand::None || Now < NextAt)
		{
			return EUiCommand::None;
		}
		NextAt += UiRepeatInterval;
		if (NextAt <= Now)
		{
			NextAt = Now + UiRepeatInterval;
		}
		return Held;
	}
} // namespace Ceniza
