#include "CenizaUiStyle.h"

#include "Styling/CoreStyle.h"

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
} // namespace CenizaUi
