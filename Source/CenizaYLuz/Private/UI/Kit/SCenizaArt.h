#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

#include "CenizaUiArt.h"

/** One drawing of the interface at a given size, ringed in Tinta when it stands straight over the scene. */
class SCenizaArt : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaArt) : _Art(CenizaUiArt::EArt::Spark), _Side(32.0f), _Tint(FLinearColor::White), _Ring(0.0f) {}
	SLATE_ARGUMENT(CenizaUiArt::EArt, Art)
	SLATE_ARGUMENT(float, Side)
	SLATE_ATTRIBUTE(FLinearColor, Tint)
	/** Thickness of the ring, in design pixels; 0: none. */
	SLATE_ARGUMENT(float, Ring)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
	TAttribute<FLinearColor> Tint;
	CenizaUiArt::EArt Art = CenizaUiArt::EArt::Spark;
	float Side = 32.0f;
	float Ring = 0.0f;
};
