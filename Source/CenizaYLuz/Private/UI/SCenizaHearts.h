#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

/**
 * The player's life in heart pieces, filled by quarters, straight over the scene: each piece has the dark hollow of the whole
 * heart, the filled quarters (top left, bottom left, bottom right, top right) and a light outline ringed with dark. It is
 * counted by shape, not by colour. More pieces than fit in a row go to the next one. The last piece with life can be drawn
 * larger (low life).
 */
class SCenizaHearts : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaHearts)
		: _Quarters(0), _MaxQuarters(0), _QuartersPerHeart(4), _PieceSize(48.0f), _PerRow(9), _LastScale(1.0f), _Growth(0.0f)
	{
	}
	SLATE_ATTRIBUTE(int32, Quarters)
	SLATE_ATTRIBUTE(int32, MaxQuarters)
	SLATE_ATTRIBUTE(int32, QuartersPerHeart)
	/** Side of a piece, in design pixels. */
	SLATE_ARGUMENT(float, PieceSize)
	SLATE_ARGUMENT(int32, PerRow)
	/** Size of the last piece with life over the others. */
	SLATE_ATTRIBUTE(float, LastScale)
	/** The most LastScale goes over 1: its room is kept all the time. */
	SLATE_ARGUMENT(float, Growth)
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
	TAttribute<float> LastScale;
	float PieceSize = 48.0f;
	int32 PerRow = 9;
	float Growth = 0.0f;
};
