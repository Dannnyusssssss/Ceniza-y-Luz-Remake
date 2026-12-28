#include "SCenizaArt.h"

void SCenizaArt::Construct(const FArguments& InArgs)
{
	Art = InArgs._Art;
	Side = InArgs._Side;
	Tint = InArgs._Tint;
	Ring = InArgs._Ring;
}

FVector2D SCenizaArt::ComputeDesiredSize(float) const
{
	return FVector2D(Side, Side);
}

int32 SCenizaArt::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	FLinearColor Color = Tint.Get(FLinearColor::White);
	Color.A *= InWidgetStyle.GetColorAndOpacityTint().A;
	// Centred in what it is given, never stretched.
	const FVector2f Offset = (FVector2f(AllottedGeometry.GetLocalSize()) - FVector2f(Side)) * 0.5f;
	CenizaUiArt::PaintRinged(OutDrawElements, LayerId, AllottedGeometry, Offset, FVector2f(Side), Art, Color, Ring);
	return LayerId + 2;
}
