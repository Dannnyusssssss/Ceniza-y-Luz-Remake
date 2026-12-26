#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateColor.h"

struct FScrollBarStyle;
struct FSlateBrush;

/**
 * Look of the menus. Plain dark panels with light text: every text/background pair is above the 4.5:1 contrast the game promises
 * (light text on near-black is over 12:1; dark text on the amber focus colour is over 9:1). The focus is always shown three
 * ways, never by colour alone: an amber fill, a white frame and a ">" mark.
 */
namespace CenizaUi
{
	inline const FLinearColor Backdrop = FLinearColor(0.055f, 0.043f, 0.070f, 0.97f);
	inline const FLinearColor PanelColor = FLinearColor(0.110f, 0.092f, 0.140f, 1.0f);
	inline const FLinearColor ButtonColor = FLinearColor(0.180f, 0.150f, 0.220f, 1.0f);
	inline const FLinearColor TextColor = FLinearColor(0.957f, 0.929f, 0.878f, 1.0f);
	inline const FLinearColor TextDimColor = FLinearColor(0.810f, 0.776f, 0.722f, 1.0f);
	inline const FLinearColor AccentColor = FLinearColor(0.949f, 0.663f, 0.231f, 1.0f);
	inline const FLinearColor OnAccentColor = FLinearColor(0.102f, 0.071f, 0.031f, 1.0f);
	inline const FLinearColor FrameColor = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f);
	inline const FLinearColor NoticeColor = FLinearColor(0.30f, 0.18f, 0.10f, 1.0f);
	inline const FLinearColor Clear = FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);

	/** The scroll bar: its thumb (and while held or hovered) over its track. */
	inline const FLinearColor ScrollTrackColor = FLinearColor(0.015f, 0.012f, 0.022f, 1.0f);
	inline const FLinearColor ScrollThumbColor = TextColor;
	inline const FLinearColor ScrollThumbHeldColor = AccentColor;

	/** Font sizes, in the 1080-line design space (the whole interface is scaled by the text size setting). */
	inline constexpr int32 TitleSize = 56;
	inline constexpr int32 HeadingSize = 32;
	inline constexpr int32 BodySize = 24;
	inline constexpr int32 SmallSize = 20;

	/** Widest text column, in design pixels. */
	inline constexpr float ColumnWidth = 980.0f;

	FSlateFontInfo Font(int32 Size, bool bBold = false);

	/** A plain white box; tint it with the border's colour. */
	const FSlateBrush* Solid();

	/** The look of every scroll bar of the menus. */
	const FScrollBarStyle& ScrollBarStyle();
} // namespace CenizaUi
