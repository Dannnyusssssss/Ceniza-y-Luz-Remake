#include "SCenizaCharges.h"

#include "CenizaUiStyle.h"

namespace
{
	/** A diamond over its height, and the gap between two. */
	constexpr float DiamondNarrow = 0.72f;
	constexpr float DiamondGap = 0.3f;
	/** How much an empty one grows and thickens at the top of the pulse. */
	constexpr float DiamondSwell = 0.25f;
	constexpr float DiamondLine = 2.0f;
	constexpr float DiamondThicken = 2.0f;
} // namespace

void SCenizaCharges::Construct(const FArguments& InArgs)
{
	Count = InArgs._Count;
	Filled = InArgs._Filled;
	Pulse = InArgs._Pulse;
	Height = InArgs._Height;
	Room = InArgs._Room;
}

FVector2D SCenizaCharges::ComputeDesiredSize(float) const
{
	const int32 Places = FMath::Max(Count.Get(0), Room);
	const float Width = Places * Height * (DiamondNarrow + DiamondGap);
	// Room around for the ring and the swell.
	return FVector2D(Width, Height * (1.0f + DiamondSwell));
}

int32 SCenizaCharges::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Total = Count.Get(0);
	const int32 Whole = Filled.Get(0);
	const float Strength = FMath::Clamp(Pulse.Get(0.0f), 0.0f, 1.0f);
	const float Middle = static_cast<float>(AllottedGeometry.GetLocalSize().Y) * 0.5f;
	for (int32 Index = 0; Index < Total; ++Index)
	{
		FCenizaDiamond Diamond;
		Diamond.bWhole = Index < Whole;
		const float Grown = Diamond.bWhole ? 0.0f : Strength;
		Diamond.Centre = FVector2f((Index + 0.5f) * Height * (DiamondNarrow + DiamondGap), Middle);
		Diamond.Half = FVector2f(Height * DiamondNarrow, Height) * 0.5f * (1.0f + DiamondSwell * Grown) * 0.9f;
		Diamond.Line = DiamondLine + DiamondThicken * Grown;
		Diamond.Ring = static_cast<float>(CenizaUi::Metric::MinOutline);
		Diamond.Opacity = InWidgetStyle.GetColorAndOpacityTint().A;
		Painter.Paint(OutDrawElements, LayerId, AllottedGeometry, Diamond);
	}
	return LayerId + 2;
}
