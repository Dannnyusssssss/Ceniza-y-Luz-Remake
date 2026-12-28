#pragma once

#include "CoreMinimal.h"

/* Which drawing shows a key or button in the interface's hints. The drawings are generic: no maker's colours or marks. */
namespace Ceniza
{
	enum class EUiGlyph : uint8
	{
		/** A keyboard key cap with the key's name on it. */
		KeyCap,
		MouseLeft,
		MouseRight,
		MouseWheel,
		/** A round button with its letter. */
		PadButton,
		/** A shoulder button with LB or RB. */
		PadShoulder,
		/** A trigger with LT or RT. */
		PadTrigger,
		PadStick,
		PadDpadUp,
		PadDpadDown,
		PadDpadLeft,
		PadDpadRight,
		PadMenu,
	};

	struct FUiGlyph
	{
		EUiGlyph Shape = EUiGlyph::KeyCap;
		/** Written on the drawing (A, LB...); null for a key cap (its name comes from the texts) and for drawings without letters. */
		const TCHAR* Letters = nullptr;
	};

	/** The drawing for an engine key name. Anything unknown is a key cap. */
	CENIZALOGIC_API FUiGlyph GetUiGlyph(const FString& KeyName);
} // namespace Ceniza
