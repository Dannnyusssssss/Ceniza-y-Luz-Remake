#include "CenizaUiStyle.h"

#include "Brushes/SlateColorBrush.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"

namespace CenizaUi
{
	FSlateFontInfo Font(int32 Size, bool bBold)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	}

	const FSlateBrush* Solid()
	{
		return FCoreStyle::Get().GetBrush("WhiteBrush");
	}

	const FScrollBarStyle& ScrollBarStyle()
	{
		static const FScrollBarStyle Style = []
		{
			const FSlateColorBrush Track(ScrollTrackColor);
			const FSlateColorBrush Thumb(ScrollThumbColor);
			const FSlateColorBrush Held(ScrollThumbHeldColor);
			return FScrollBarStyle()
				.SetVerticalBackgroundImage(Track)
				.SetVerticalTopSlotImage(Track)
				.SetVerticalBottomSlotImage(Track)
				.SetNormalThumbImage(Thumb)
				.SetHoveredThumbImage(Held)
				.SetDraggedThumbImage(Held);
		}();
		return Style;
	}
} // namespace CenizaUi
