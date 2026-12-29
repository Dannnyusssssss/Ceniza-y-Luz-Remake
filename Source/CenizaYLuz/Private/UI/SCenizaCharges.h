#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

#include "Kit/CenizaDiamond.h"

/**
 * The charges of Light: a row of diamonds, whole while they are there and only their outline once spent. A shot with no
 * charge makes the outlines swell once (Pulse from 0 to 1; held still with "Reduce motion" or "Reduce flashing").
 */
class SCenizaCharges : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaCharges) : _Count(0), _Filled(0), _Pulse(0.0f), _Height(24.0f), _Room(0) {}
	SLATE_ATTRIBUTE(int32, Count)
	SLATE_ATTRIBUTE(int32, Filled)
	SLATE_ATTRIBUTE(float, Pulse)
	/** Height of a diamond, in design pixels. */
	SLATE_ARGUMENT(float, Height)
	/** Diamonds it keeps room for, so nothing beside it moves. */
	SLATE_ARGUMENT(int32, Room)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
	TAttribute<int32> Count;
	TAttribute<int32> Filled;
	TAttribute<float> Pulse;
	float Height = 24.0f;
	int32 Room = 0;
	FCenizaDiamondPainter Painter;
};
