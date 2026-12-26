#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

/**
 * The boss's life bar. Its state also reads without colour: the armour is a hatching and a thick frame, the stagger a row of
 * chevrons, and a mark shows where the second stage starts. Nothing in it moves or blinks.
 */
class SCenizaBossBar : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaBossBar) : _Fraction(0.0f), _Mark(0.0f), _Armored(false), _Staggered(false) {}
	SLATE_ATTRIBUTE(float, Fraction)
	SLATE_ATTRIBUTE(float, Mark)
	SLATE_ATTRIBUTE(bool, Armored)
	SLATE_ATTRIBUTE(bool, Staggered)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
	TAttribute<float> Fraction;
	TAttribute<float> Mark;
	TAttribute<bool> Armored;
	TAttribute<bool> Staggered;
};
