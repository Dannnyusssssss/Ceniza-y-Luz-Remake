#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "../CenizaUiStyle.h"

/**
 * The dark veil behind text over the 3D scene (never a box): opaque enough over everything it holds plus a margin, and
 * fading to nothing only after that. A side with a fade length fades; a side without one carries on to the edge of the
 * screen. It fades along one axis (a left/right or a top/bottom); a left fade together with a right or a top one fades both
 * axes at once (words in the middle of the scene, or a corner).
 *
 * With Outset the fades are drawn around the widget and take no room in the layout: only what it holds, and its margin, do.
 */
class SCenizaVeil : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaVeil) : _Fade(FMargin(0.0f)), _Opacity(CenizaUi::Metric::VeilOpacity), _Outset(false) {}
	SLATE_DEFAULT_SLOT(FArguments, Content)
	/** Length of the fade on each side, in design pixels. */
	SLATE_ARGUMENT(FMargin, Fade)
	SLATE_ARGUMENT(float, Opacity)
	SLATE_ARGUMENT(bool, Outset)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	/** A veil that fades along both axes: wherever it has a fade length. */
	void PaintSoft(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGeometry& AllottedGeometry, const FVector2f& Min,
		const FVector2f& Max, float TintOpacity) const;

	FMargin Fade;
	float Opacity = CenizaUi::Metric::VeilOpacity;
	bool bOutset = false;
};
