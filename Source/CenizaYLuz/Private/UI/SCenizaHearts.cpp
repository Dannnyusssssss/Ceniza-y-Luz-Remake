#include "SCenizaHearts.h"

#include "CenizaUiStyle.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderTransform.h"
#include "Styling/CoreStyle.h"

namespace
{
	/** Size of one heart and the gap between two, in design pixels. */
	constexpr float HeartSize = 40.0f;
	constexpr float HeartGap = 8.0f;
	/** Points of the outline (the classic heart curve, sampled). */
	constexpr int32 OutlinePoints = 36;

	/** The heart outline in a box of 1 x 1 (y down), starting at the notch on top and going around. */
	const TArray<FVector2f>& HeartOutline()
	{
		static const TArray<FVector2f> Outline = []
		{
			TArray<FVector2f> Points;
			Points.Reserve(OutlinePoints);
			for (int32 Index = 0; Index < OutlinePoints; ++Index)
			{
				const float T = 2.0f * UE_PI * static_cast<float>(Index) / OutlinePoints;
				const float X = 16.0f * FMath::Pow(FMath::Sin(T), 3.0f);
				const float Y = 13.0f * FMath::Cos(T) - 5.0f * FMath::Cos(2.0f * T) - 2.0f * FMath::Cos(3.0f * T) - FMath::Cos(4.0f * T);
				// X in [-16, 16], Y in about [-17, 12]: into [0, 1] with the y axis down.
				Points.Add(FVector2f(0.5f + X / 34.0f, 0.5f - (Y + 2.5f) / 34.0f));
			}
			return Points;
		}();
		return Outline;
	}

	void FillHeart(
		FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2f& Origin, float Size, const FColor& Color)
	{
		const TArray<FVector2f>& Outline = HeartOutline();
		TArray<FSlateVertex> Vertices;
		TArray<SlateIndex> Indices;
		Vertices.Reserve(Outline.Num() + 1);
		Indices.Reserve(Outline.Num() * 3);
		const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
		// Fan from the middle of the heart (the shape is star-shaped around it).
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
			Transform, Origin + FVector2f(0.5f, 0.48f) * Size, FVector2f::ZeroVector, Color));
		for (const FVector2f& Point : Outline)
		{
			Vertices.Add(
				FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Origin + Point * Size, FVector2f::ZeroVector, Color));
		}
		for (int32 Index = 0; Index < Outline.Num(); ++Index)
		{
			Indices.Add(0);
			Indices.Add(1 + Index);
			Indices.Add(1 + (Index + 1) % Outline.Num());
		}
		const FSlateResourceHandle Handle = FCoreStyle::Get().GetBrush("WhiteBrush")->GetRenderingResource();
		FSlateDrawElement::MakeCustomVerts(Out, Layer, Handle, Vertices, Indices, nullptr, 0, 0);
	}

	void OutlineHeart(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2f& Origin, float Size,
		const FLinearColor& Color)
	{
		const TArray<FVector2f>& Outline = HeartOutline();
		TArray<FVector2f> Line;
		Line.Reserve(Outline.Num() + 1);
		for (const FVector2f& Point : Outline)
		{
			Line.Add(Origin + Point * Size);
		}
		const FVector2f First = Line[0];
		Line.Add(First);
		FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), Line, ESlateDrawEffect::None, Color, true, 2.0f);
	}
} // namespace

void SCenizaHearts::Construct(const FArguments& InArgs)
{
	Quarters = InArgs._Quarters;
	MaxQuarters = InArgs._MaxQuarters;
	QuartersPerHeart = InArgs._QuartersPerHeart;
}

int32 SCenizaHearts::GetHeartCount() const
{
	const int32 PerHeart = FMath::Max(QuartersPerHeart.Get(4), 1);
	return FMath::DivideAndRoundUp(FMath::Max(MaxQuarters.Get(0), 0), PerHeart);
}

FVector2D SCenizaHearts::ComputeDesiredSize(float) const
{
	const int32 Count = FMath::Max(GetHeartCount(), 1);
	return FVector2D(Count * HeartSize + (Count - 1) * HeartGap, HeartSize);
}

int32 SCenizaHearts::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 PerHeart = FMath::Max(QuartersPerHeart.Get(4), 1);
	const int32 Count = GetHeartCount();
	int32 Left = FMath::Clamp(Quarters.Get(0), 0, FMath::Max(MaxQuarters.Get(0), 0));

	// Custom vertices carry the colour as it is (no sRGB step), so the linear value goes in unchanged.
	const FColor Empty = FLinearColor(0.20f, 0.17f, 0.24f, 1.0f).ToFColor(false);
	const FColor Full = FLinearColor(0.95f, 0.30f, 0.33f, 1.0f).ToFColor(false);
	for (int32 Heart = 0; Heart < Count; ++Heart)
	{
		const FVector2f Origin(Heart * (HeartSize + HeartGap), 0.0f);
		FillHeart(OutDrawElements, LayerId, AllottedGeometry, Origin, HeartSize, Empty);

		const int32 Filled = FMath::Clamp(Left, 0, PerHeart);
		Left -= Filled;
		if (Filled > 0)
		{
			// Filled from the left, a quarter at a time.
			const float Width = HeartSize * static_cast<float>(Filled) / static_cast<float>(PerHeart);
			const FSlateRect Clip = TransformRect(
				AllottedGeometry.GetAccumulatedRenderTransform(), FSlateRect(Origin.X, Origin.Y, Origin.X + Width, Origin.Y + HeartSize));
			OutDrawElements.PushClip(FSlateClippingZone(Clip));
			FillHeart(OutDrawElements, LayerId + 1, AllottedGeometry, Origin, HeartSize, Full);
			OutDrawElements.PopClip();
		}
		OutlineHeart(OutDrawElements, LayerId + 2, AllottedGeometry, Origin, HeartSize, CenizaUi::FrameColor);
	}
	return LayerId + 3;
}
