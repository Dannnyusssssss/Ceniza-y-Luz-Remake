#include "SCenizaCounterBar.h"

#include "Kit/CenizaUiArt.h"

#include "CenizaUiStyle.h"

namespace
{
	/** Tinta around, the light frame and the dark track inside it. */
	constexpr float BarRing = 2.0f;
	constexpr float BarFrame = 2.0f;
	constexpr float BarInner = 2.0f;
} // namespace

void SCenizaCounterBar::Construct(const FArguments& InArgs)
{
	Share = InArgs._Share;
	Width = InArgs._Width;
	Height = InArgs._Height;
}

FVector2D SCenizaCounterBar::ComputeDesiredSize(float) const
{
	return FVector2D(Width, Height);
}

int32 SCenizaCounterBar::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const float Alpha = InWidgetStyle.GetColorAndOpacityTint().A;
	const FVector2f Size(Width, Height);
	const auto Box = [&](int32 Layer, float Inset, float Long, const FLinearColor& Tint)
	{
		CenizaUiArt::PaintSolid(
			OutDrawElements, Layer, AllottedGeometry, FVector2f(Inset, Inset), FVector2f(Long, Size.Y - 2.0f * Inset), Tint);
	};
	Box(LayerId, 0.0f, Size.X, CenizaUi::Color::Ink(Alpha));
	Box(LayerId + 1, BarRing, Size.X - 2.0f * BarRing, CenizaUi::Color::Cream(Alpha));
	Box(LayerId + 2, BarRing + BarFrame, Size.X - 2.0f * (BarRing + BarFrame), CenizaUi::Color::Ink(Alpha));
	constexpr float Start = BarRing + BarFrame + BarInner;
	const float Left = (Size.X - 2.0f * Start) * FMath::Clamp(Share.Get(0.0f), 0.0f, 1.0f);
	if (Left > 0.0f)
	{
		Box(LayerId + 3, Start, Left, CenizaUi::Color::Light(Alpha));
	}
	return LayerId + 3;
}
