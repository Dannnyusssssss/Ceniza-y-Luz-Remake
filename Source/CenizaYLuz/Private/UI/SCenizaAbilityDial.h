#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

#include "Kit/CenizaUiArt.h"

/**
 * The wait of an ability on its own drawing: grey while it waits, its colours coming back from the bottom up, whole when it is
 * ready. The HUD also writes "ready" or the seconds beside it, so nothing is told by colour alone.
 */
class SCenizaAbilityDial : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaAbilityDial) : _Art(CenizaUiArt::EArt::Pulse), _Size(56.0f), _FractionLeft(0.0f) {}
	SLATE_ARGUMENT(CenizaUiArt::EArt, Art)
	/** Side of the drawing, in design pixels. */
	SLATE_ARGUMENT(float, Size)
	/** Share of the wait left: 1 just used, 0 ready. */
	SLATE_ATTRIBUTE(float, FractionLeft)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
	CenizaUiArt::EArt Art = CenizaUiArt::EArt::Pulse;
	float Size = 56.0f;
	TAttribute<float> FractionLeft;
};
