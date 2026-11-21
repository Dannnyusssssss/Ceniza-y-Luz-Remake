#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

/**
 * The player's hearts, drawn by quarters: each heart is a heart-shaped outline that fills from the left in steps of a quarter. The
 * state is also shown without colour (a filled heart is much brighter than an empty one, and every heart has a white outline) and
 * the HUD writes it in words next to it.
 */
class SCenizaHearts : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaHearts) : _Quarters(0), _MaxQuarters(0), _QuartersPerHeart(4) {}
	SLATE_ATTRIBUTE(int32, Quarters)
	SLATE_ATTRIBUTE(int32, MaxQuarters)
	SLATE_ATTRIBUTE(int32, QuartersPerHeart)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
	int32 GetHeartCount() const;

	TAttribute<int32> Quarters;
	TAttribute<int32> MaxQuarters;
	TAttribute<int32> QuartersPerHeart;
};
