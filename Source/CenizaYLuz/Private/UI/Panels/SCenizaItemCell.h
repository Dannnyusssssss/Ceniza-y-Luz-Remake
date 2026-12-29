#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

#include "../Kit/CenizaDiamond.h"
#include "../Kit/CenizaUiArt.h"
#include "../Kit/SCenizaFocusable.h"

/**
 * One cell of the inventory, in its grid or as a slot of the talismans: the drawing and a short caption. The focus is shown four ways: a
 * double outline, a spark in the corner, a slightly larger size and a lighter background.
 */
class SCenizaItemCell : public SCenizaFocusable
{
public:
	SLATE_BEGIN_ARGS(SCenizaItemCell) : _Art(CenizaUiArt::EArt::Spark), _Width(160.0f), _Equipped(false), _Empty(false) {}
	SLATE_ARGUMENT(CenizaUiArt::EArt, Art)
	SLATE_ARGUMENT(FText, Caption)
	SLATE_ARGUMENT(float, Width)
	/** A worn talisman: a whole diamond in the corner. */
	SLATE_ARGUMENT(bool, Equipped)
	/** With a heading the cell is a wide one, for a slot: the drawing on the left, the heading over the caption. */
	SLATE_ARGUMENT(FText, Heading)
	/** A slot with nothing in it: an outlined diamond instead of the drawing. */
	SLATE_ARGUMENT(bool, Empty)
	SLATE_EVENT(FSimpleDelegate, OnPressed)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	virtual void Activate() override;

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

protected:
	virtual void OnFocusChanged(bool bFocused) override;

private:
	FSimpleDelegate OnPressed;
	FCenizaDiamondPainter Painter;
	bool bEquipped = false;
	bool bEmpty = false;
	bool bWide = false;
};
