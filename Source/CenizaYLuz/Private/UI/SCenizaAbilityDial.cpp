#include "SCenizaAbilityDial.h"

#include "Rendering/DrawElements.h"

#include "CenizaUiStyle.h"

namespace
{
	/** The drawing while it waits. */
	const FLinearColor Waiting(0.22f, 0.22f, 0.22f, 1.0f);
} // namespace

void SCenizaAbilityDial::Construct(const FArguments& InArgs)
{
	Art = InArgs._Art;
	Size = InArgs._Size;
	FractionLeft = InArgs._FractionLeft;
}

FVector2D SCenizaAbilityDial::ComputeDesiredSize(float) const
{
	return FVector2D(Size, Size);
}

int32 SCenizaAbilityDial::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const float Left = FMath::Clamp(FractionLeft.Get(0.0f), 0.0f, 1.0f);
	const float Alpha = InWidgetStyle.GetColorAndOpacityTint().A;
	const auto Draw = [&](int32 Layer, const FLinearColor& Tint)
	{
		CenizaUiArt::Paint(
			OutDrawElements, Layer, AllottedGeometry, FVector2f::ZeroVector, FVector2f(Size), Art, Tint.CopyWithNewOpacity(Alpha));
	};
	// Straight over the scene: ringed in Tinta, whole or waiting.
	CenizaUiArt::PaintRinged(OutDrawElements, LayerId, AllottedGeometry, FVector2f::ZeroVector, FVector2f(Size), Art,
		(Left <= 0.0f ? FLinearColor::White : Waiting).CopyWithNewOpacity(Alpha), CenizaUi::Metric::MinOutline);
	if (Left <= 0.0f)
	{
		return LayerId + 2;
	}
	OutDrawElements.PushClip(FSlateClippingZone(
		AllottedGeometry.MakeChild(FVector2f(Size, Size * (1.0f - Left)), FSlateLayoutTransform(FVector2f(0.0f, Size * Left)))));
	Draw(LayerId + 2, FLinearColor::White);
	OutDrawElements.PopClip();
	return LayerId + 3;
}
