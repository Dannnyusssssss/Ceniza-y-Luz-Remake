#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

#include "../Kit/CenizaUiArt.h"
#include "../Kit/SCenizaFocusable.h"

/**
 * One cell of the inventory's grid: the drawing and a short caption. The focus is shown four ways: a double outline, a spark
 * in the corner, a slightly larger size and a lighter background.
 */
class SCenizaItemCell : public SCenizaFocusable
{
public:
	SLATE_BEGIN_ARGS(SCenizaItemCell) : _Art(CenizaUiArt::EArt::Spark), _Width(160.0f) {}
	SLATE_ARGUMENT(CenizaUiArt::EArt, Art)
	SLATE_ARGUMENT(FText, Caption)
	SLATE_ARGUMENT(float, Width)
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
};
