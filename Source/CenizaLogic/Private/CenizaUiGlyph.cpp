#include "CenizaUiGlyph.h"

namespace Ceniza
{
	namespace
	{
		struct FGlyphKey
		{
			const TCHAR* Name;
			EUiGlyph Shape;
			const TCHAR* Letters;
		};

		const FGlyphKey GlyphKeys[] = {
			{TEXT("LeftMouseButton"), EUiGlyph::MouseLeft, nullptr},
			{TEXT("RightMouseButton"), EUiGlyph::MouseRight, nullptr},
			{TEXT("MiddleMouseButton"), EUiGlyph::MouseWheel, nullptr},
			{TEXT("Gamepad_FaceButton_Bottom"), EUiGlyph::PadButton, TEXT("A")},
			{TEXT("Gamepad_FaceButton_Right"), EUiGlyph::PadButton, TEXT("B")},
			{TEXT("Gamepad_FaceButton_Left"), EUiGlyph::PadButton, TEXT("X")},
			{TEXT("Gamepad_FaceButton_Top"), EUiGlyph::PadButton, TEXT("Y")},
			{TEXT("Gamepad_LeftShoulder"), EUiGlyph::PadShoulder, TEXT("LB")},
			{TEXT("Gamepad_RightShoulder"), EUiGlyph::PadShoulder, TEXT("RB")},
			{TEXT("Gamepad_LeftTrigger"), EUiGlyph::PadTrigger, TEXT("LT")},
			{TEXT("Gamepad_RightTrigger"), EUiGlyph::PadTrigger, TEXT("RT")},
			{TEXT("Gamepad_LeftThumbstick"), EUiGlyph::PadStick, TEXT("L")},
			{TEXT("Gamepad_RightThumbstick"), EUiGlyph::PadStick, TEXT("R")},
			{TEXT("Gamepad_DPad_Up"), EUiGlyph::PadDpadUp, nullptr},
			{TEXT("Gamepad_DPad_Down"), EUiGlyph::PadDpadDown, nullptr},
			{TEXT("Gamepad_DPad_Left"), EUiGlyph::PadDpadLeft, nullptr},
			{TEXT("Gamepad_DPad_Right"), EUiGlyph::PadDpadRight, nullptr},
			{TEXT("Gamepad_Special_Right"), EUiGlyph::PadMenu, nullptr},
		};
	} // namespace

	FUiGlyph GetUiGlyph(const FString& KeyName)
	{
		for (const FGlyphKey& Key : GlyphKeys)
		{
			if (KeyName == Key.Name)
			{
				return {Key.Shape, Key.Letters};
			}
		}
		return {};
	}
} // namespace Ceniza
