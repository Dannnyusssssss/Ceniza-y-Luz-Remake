#include "SCenizaBossBar.h"

#include "CenizaHudParts.h"
#include "CenizaUiStyle.h"
#include "Rendering/DrawElements.h"

namespace
{
	/** Sizes in design pixels. */
	constexpr float BarWidth = 720.0f;
	constexpr float BarHeight = CenizaHudParts::BossBarHeight;
	constexpr float FrameThickness = 2.0f;
	constexpr float ArmorFrameThickness = 5.0f;
	constexpr float HatchGap = 14.0f;
	constexpr float HatchThickness = 4.0f;
	constexpr float ChevronGap = 34.0f;
	constexpr float ChevronDepth = 10.0f;
	constexpr float MarkThickness = 3.0f;
} // namespace

void SCenizaBossBar::Construct(const FArguments& InArgs)
{
	Fraction = InArgs._Fraction;
	Mark = InArgs._Mark;
	Armored = InArgs._Armored;
	Staggered = InArgs._Staggered;
}

FVector2D SCenizaBossBar::ComputeDesiredSize(float) const
{
	return FVector2D(BarWidth, BarHeight);
}

int32 SCenizaBossBar::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const auto Box = [&OutDrawElements, &AllottedGeometry](
						 int32 Layer, const FVector2f& At, const FVector2f& Extent, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(Extent, FSlateLayoutTransform(At)),
			CenizaUi::Solid(), ESlateDrawEffect::None, Color);
	};
	const auto Line = [&OutDrawElements, &AllottedGeometry](
						  int32 Layer, TArray<FVector2f>&& Points, const FLinearColor& Color, float Thickness)
	{
		FSlateDrawElement::MakeLines(
			OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
	};

	// Its frame is double: light inside, dark around it, so it is seen over any scene.
	const float Outer = CenizaHudParts::BarRim;
	Box(LayerId, FVector2f(-Outer), Size + FVector2f(2.0f * Outer), CenizaUi::Color::Ink());
	Box(LayerId, FVector2f::ZeroVector, Size, CenizaHudParts::BossTrack);
	const float Fill = Size.X * FMath::Clamp(Fraction.Get(0.0f), 0.0f, 1.0f);
	if (Fill > 0.0f)
	{
		Box(LayerId + 1, FVector2f::ZeroVector, FVector2f(Fill, Size.Y), CenizaUi::Color::Light());
	}

	const bool bArmored = Armored.Get(false);
	OutDrawElements.PushClip(FSlateClippingZone(AllottedGeometry));
	if (bArmored)
	{
		for (float X = -Size.Y; X < Size.X; X += HatchGap)
		{
			Line(LayerId + 2, {FVector2f(X, Size.Y), FVector2f(X + Size.Y, 0.0f)}, CenizaHudParts::BossTrack, HatchThickness);
		}
	}
	else if (Staggered.Get(false))
	{
		for (float X = ChevronGap * 0.5f; X < Fill; X += ChevronGap)
		{
			Line(LayerId + 2, {FVector2f(X, 0.0f), FVector2f(X + ChevronDepth, Size.Y * 0.5f), FVector2f(X, Size.Y)},
				CenizaHudParts::BossTrack, HatchThickness);
		}
	}
	OutDrawElements.PopClip();

	const float MarkX = Size.X * FMath::Clamp(Mark.Get(0.0f), 0.0f, 1.0f);
	if (MarkX > 0.0f)
	{
		Box(LayerId + 3, FVector2f(MarkX - MarkThickness * 0.5f, 0.0f), FVector2f(MarkThickness, Size.Y), CenizaUi::Color::Cream());
	}

	const float Edge = bArmored ? ArmorFrameThickness : FrameThickness;
	Box(LayerId + 4, FVector2f::ZeroVector, FVector2f(Size.X, Edge), CenizaUi::Color::Cream());
	Box(LayerId + 4, FVector2f(0.0f, Size.Y - Edge), FVector2f(Size.X, Edge), CenizaUi::Color::Cream());
	Box(LayerId + 4, FVector2f::ZeroVector, FVector2f(Edge, Size.Y), CenizaUi::Color::Cream());
	Box(LayerId + 4, FVector2f(Size.X - Edge, 0.0f), FVector2f(Edge, Size.Y), CenizaUi::Color::Cream());
	return LayerId + 5;
}
