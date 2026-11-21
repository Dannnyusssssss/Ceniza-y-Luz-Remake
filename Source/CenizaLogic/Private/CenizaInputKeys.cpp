#include "CenizaInputBindings.h"

namespace Ceniza
{
	namespace
	{
		constexpr const TCHAR* GamepadPrefix = TEXT("Gamepad_");

		/**
		 * Key names the game accepts, as the engine names them. Control, Alt, Tab, the system keys and the console key
		 * are not here on purpose: they are never game keys.
		 */
		constexpr const TCHAR* KnownKeys[] = {
			// Letters and digits.
			TEXT("A"),
			TEXT("B"),
			TEXT("C"),
			TEXT("D"),
			TEXT("E"),
			TEXT("F"),
			TEXT("G"),
			TEXT("H"),
			TEXT("I"),
			TEXT("J"),
			TEXT("K"),
			TEXT("L"),
			TEXT("M"),
			TEXT("N"),
			TEXT("O"),
			TEXT("P"),
			TEXT("Q"),
			TEXT("R"),
			TEXT("S"),
			TEXT("T"),
			TEXT("U"),
			TEXT("V"),
			TEXT("W"),
			TEXT("X"),
			TEXT("Y"),
			TEXT("Z"),
			TEXT("Zero"),
			TEXT("One"),
			TEXT("Two"),
			TEXT("Three"),
			TEXT("Four"),
			TEXT("Five"),
			TEXT("Six"),
			TEXT("Seven"),
			TEXT("Eight"),
			TEXT("Nine"),
			// Number pad.
			TEXT("NumPadZero"),
			TEXT("NumPadOne"),
			TEXT("NumPadTwo"),
			TEXT("NumPadThree"),
			TEXT("NumPadFour"),
			TEXT("NumPadFive"),
			TEXT("NumPadSix"),
			TEXT("NumPadSeven"),
			TEXT("NumPadEight"),
			TEXT("NumPadNine"),
			// Function keys.
			TEXT("F1"),
			TEXT("F2"),
			TEXT("F3"),
			TEXT("F4"),
			TEXT("F5"),
			TEXT("F6"),
			TEXT("F7"),
			TEXT("F8"),
			TEXT("F9"),
			TEXT("F10"),
			TEXT("F11"),
			TEXT("F12"),
			// Navigation and editing.
			TEXT("Up"),
			TEXT("Down"),
			TEXT("Left"),
			TEXT("Right"),
			TEXT("SpaceBar"),
			TEXT("Enter"),
			TEXT("BackSpace"),
			TEXT("Escape"),
			TEXT("LeftShift"),
			TEXT("RightShift"),
			TEXT("Home"),
			TEXT("End"),
			TEXT("PageUp"),
			TEXT("PageDown"),
			TEXT("Insert"),
			TEXT("Delete"),
			// Punctuation.
			TEXT("Semicolon"),
			TEXT("Comma"),
			TEXT("Period"),
			TEXT("Slash"),
			TEXT("Hyphen"),
			TEXT("Equals"),
			TEXT("LeftBracket"),
			TEXT("RightBracket"),
			TEXT("Apostrophe"),
			TEXT("Backslash"),
			// Mouse buttons (movement of the mouse is not a binding).
			TEXT("LeftMouseButton"),
			TEXT("RightMouseButton"),
			TEXT("MiddleMouseButton"),
			TEXT("ThumbMouseButton"),
			TEXT("ThumbMouseButton2"),
			TEXT("MouseScrollUp"),
			TEXT("MouseScrollDown"),
			// Gamepad buttons (sticks are fixed to movement and camera).
			TEXT("Gamepad_FaceButton_Bottom"),
			TEXT("Gamepad_FaceButton_Right"),
			TEXT("Gamepad_FaceButton_Left"),
			TEXT("Gamepad_FaceButton_Top"),
			TEXT("Gamepad_LeftShoulder"),
			TEXT("Gamepad_RightShoulder"),
			TEXT("Gamepad_LeftTrigger"),
			TEXT("Gamepad_RightTrigger"),
			TEXT("Gamepad_DPad_Up"),
			TEXT("Gamepad_DPad_Down"),
			TEXT("Gamepad_DPad_Left"),
			TEXT("Gamepad_DPad_Right"),
			TEXT("Gamepad_Special_Left"),
			TEXT("Gamepad_Special_Right"),
			TEXT("Gamepad_LeftThumbstick"),
			TEXT("Gamepad_RightThumbstick"),
		};
	} // namespace

	TConstArrayView<const TCHAR*> GetKnownKeyNames()
	{
		return MakeArrayView(KnownKeys);
	}

	bool IsKnownKey(const FString& KeyName)
	{
		if (KeyName.Len() < 1 || KeyName.Len() > MaxKeyNameLength)
		{
			return false;
		}
		for (const TCHAR* Known : KnownKeys)
		{
			if (KeyName.Equals(Known, ESearchCase::CaseSensitive))
			{
				return true;
			}
		}
		return false;
	}

	bool IsGamepadKey(const FString& KeyName)
	{
		return KeyName.StartsWith(GamepadPrefix, ESearchCase::CaseSensitive);
	}
} // namespace Ceniza
