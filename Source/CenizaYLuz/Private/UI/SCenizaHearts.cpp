#include "SCenizaHearts.h"

#include "Rendering/DrawElements.h"

#include "CenizaUiStyle.h"
#include "Kit/CenizaUiArt.h"

using namespace CenizaUi;

namespace
{
	/** The dark hollow under the filled quarters. */
	constexpr float HollowOpacity = 0.65f;
	constexpr float PieceGap = 2.0f;
} // namespace

void SCenizaHearts::Construct(const FArguments& InArgs)
{
	Quarters = InArgs._Quarters;
	MaxQuarters = InArgs._MaxQuarters;
	QuartersPerHeart = InArgs._QuartersPerHeart;
	LastScale = InArgs._LastScale;
	PieceSize = InArgs._PieceSize;
	PerRow = FMath::Max(InArgs._PerRow, 1);
	Growth = FMath::Max(InArgs._Growth, 0.0f);
}

int32 SCenizaHearts::GetHeartCount() const
{
	const int32 PerHeart = FMath::Max(QuartersPerHeart.Get(4), 1);
	return FMath::DivideAndRoundUp(FMath::Max(MaxQuarters.Get(0), 0), PerHeart);
}

FVector2D SCenizaHearts::ComputeDesiredSize(float) const
{
	const int32 Count = FMath::Max(GetHeartCount(), 1);
	const int32 Across = FMath::Min(Count, PerRow);
	const int32 Down = FMath::DivideAndRoundUp(Count, PerRow);
	const float Room = PieceSize * Growth;
	return FVector2D(Across * PieceSize + (Across - 1) * PieceGap + Room, Down * PieceSize + (Down - 1) * PieceGap + Room);
}

int32 SCenizaHearts::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 PerHeart = FMath::Max(QuartersPerHeart.Get(4), 1);
	const int32 Count = GetHeartCount();
	const int32 Life = FMath::Clamp(Quarters.Get(0), 0, FMath::Max(MaxQuarters.Get(0), 0));
	const int32 Last = FMath::DivideAndRoundUp(Life, PerHeart) - 1;
	const float Alpha = InWidgetStyle.GetColorAndOpacityTint().A;

	for (int32 Heart = 0; Heart < Count; ++Heart)
	{
		const float Scale = Heart == Last ? LastScale.Get(1.0f) : 1.0f;
		const float Side = PieceSize * Scale;
		const FVector2f Centre =
			FVector2f(Heart % PerRow, Heart / PerRow) * (PieceSize + PieceGap) + FVector2f(PieceSize * (1.0f + Growth) * 0.5f);
		const FVector2f Corner = Centre - FVector2f(Side * 0.5f);
		const auto Draw = [&](int32 Layer, CenizaUiArt::EArt Art, const FLinearColor& Tint)
		{ CenizaUiArt::Paint(OutDrawElements, Layer, AllottedGeometry, Corner, FVector2f(Side), Art, Tint); };

		Draw(LayerId, CenizaUiArt::EArt::HeartFill, Color::Ink(HollowOpacity * Alpha));

		const int32 Filled = FMath::Clamp(Life - Heart * PerHeart, 0, PerHeart);
		const FLinearColor Full = Color::Heart().CopyWithNewOpacity(Alpha);
		// The part of the canvas, in halves of its side, drawn through a window.
		const auto Window = [&](const FVector2f& From, const FVector2f& Size)
		{
			OutDrawElements.PushClip(
				FSlateClippingZone(AllottedGeometry.MakeChild(Size * Side, FSlateLayoutTransform(Corner + From * Side))));
			Draw(LayerId + 1, CenizaUiArt::EArt::HeartFill, Full);
			OutDrawElements.PopClip();
		};
		if (Filled >= PerHeart)
		{
			Draw(LayerId + 1, CenizaUiArt::EArt::HeartFill, Full);
		}
		else if (Filled > 0 && PerHeart == 4)
		{
			// Top left, then the whole left half, then the bottom right too.
			Window(FVector2f(0.0f, 0.0f), FVector2f(0.5f, Filled >= 2 ? 1.0f : 0.5f));
			if (Filled >= 3)
			{
				Window(FVector2f(0.5f, 0.5f), FVector2f(0.5f, 0.5f));
			}
		}
		else if (Filled > 0)
		{
			Window(FVector2f::ZeroVector, FVector2f(static_cast<float>(Filled) / static_cast<float>(PerHeart), 1.0f));
		}
		Draw(LayerId + 2, CenizaUiArt::EArt::HeartLine, CenizaUi::Color::Fade(Alpha));
	}
	return LayerId + 3;
}
