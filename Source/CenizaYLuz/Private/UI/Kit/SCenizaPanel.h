#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "../CenizaUiStyle.h"

/** The "leaf" panel: two cut corners (top right and bottom left) and a thin border. Nothing is framed inside it. */
class SCenizaPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaPanel) : _Padding(FMargin(CenizaUi::Metric::PanelPadding)), _Opacity(0.94f) {}
	SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_ARGUMENT(FMargin, Padding)
	/** Of the background: 1 for a panel over words (a question), which must not show through. */
	SLATE_ARGUMENT(float, Opacity)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	float Fill = 1.0f;
};
