#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

#include "../CenizaUiStyle.h"

/** The motif of the game: a thread fading at both ends with a leaf-shaped spark where the two meet. A separator. */
class SCenizaThread : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaThread) : _Color(CenizaUi::Color::Line()), _SparkColor(CenizaUi::Color::Light()), _Spark(true), _Width(240.0f)
	{
	}
	SLATE_ARGUMENT(FLinearColor, Color)
	SLATE_ARGUMENT(FLinearColor, SparkColor)
	SLATE_ARGUMENT(bool, Spark)
	/** Width it asks for; it stretches with its slot. */
	SLATE_ARGUMENT(float, Width)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FLinearColor Color;
	FLinearColor SparkColor;
	bool bSpark = true;
	float Width = 240.0f;
};
