#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

/** How long the counter-attack still waits: a framed bar that empties from the right. */
class SCenizaCounterBar : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaCounterBar) : _Share(0.0f), _Width(160.0f), _Height(16.0f) {}
	/** Share of the time left: 1 just won, 0 gone. */
	SLATE_ATTRIBUTE(float, Share)
	SLATE_ARGUMENT(float, Width)
	SLATE_ARGUMENT(float, Height)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
	TAttribute<float> Share;
	float Width = 160.0f;
	float Height = 16.0f;
};
