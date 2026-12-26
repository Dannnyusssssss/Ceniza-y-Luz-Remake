#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

/**
 * The wait of an ability as a shape that fills from the bottom: a circle for the Pulse, an arrowhead for the Dash. Ready, it is
 * full and its outline thick and white; the HUD also writes "ready" or the seconds beside it, so nothing is told by colour alone.
 */
class SCenizaAbilityDial : public SLeafWidget
{
public:
	enum class EShape : uint8
	{
		Circle,
		Arrow
	};

	SLATE_BEGIN_ARGS(SCenizaAbilityDial) : _Shape(EShape::Circle), _FractionLeft(0.0f) {}
	SLATE_ARGUMENT(EShape, Shape)
	/** Share of the wait left: 1 just used, 0 ready. */
	SLATE_ATTRIBUTE(float, FractionLeft)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
	/** The outline in a box of 1 x 1, y down. Built once. */
	TArray<FVector2f> Outline;
	TAttribute<float> FractionLeft;
};
