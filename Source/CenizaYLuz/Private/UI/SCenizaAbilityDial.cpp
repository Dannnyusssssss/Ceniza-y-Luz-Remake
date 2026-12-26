#include "SCenizaAbilityDial.h"

#include "CenizaUiStyle.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderTransform.h"
#include "Styling/CoreStyle.h"

namespace
{
	/** Side of the shape, in design pixels. */
	constexpr float DialSize = 48.0f;
	constexpr int32 CirclePoints = 32;
	constexpr float ReadyOutline = 4.0f;
	constexpr float WaitingOutline = 1.5f;

	void Fill(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, TConstArrayView<FVector2f> Outline, const FColor& Color)
	{
		TArray<FSlateVertex> Vertices;
		TArray<SlateIndex> Indices;
		Vertices.Reserve(Outline.Num() + 1);
		Indices.Reserve(Outline.Num() * 3);
		const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
		// Fan from the middle (both shapes are star-shaped around it).
		Vertices.Add(
			FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(0.5f, 0.5f) * DialSize, FVector2f::ZeroVector, Color));
		for (const FVector2f& Point : Outline)
		{
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Point * DialSize, FVector2f::ZeroVector, Color));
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
} // namespace

void SCenizaAbilityDial::Construct(const FArguments& InArgs)
{
	FractionLeft = InArgs._FractionLeft;
	if (InArgs._Shape == EShape::Arrow)
	{
		Outline = {FVector2f(0.04f, 0.10f), FVector2f(0.96f, 0.50f), FVector2f(0.04f, 0.90f), FVector2f(0.28f, 0.50f)};
		return;
	}
	Outline.Reserve(CirclePoints);
	for (int32 Index = 0; Index < CirclePoints; ++Index)
	{
		const float Angle = 2.0f * UE_PI * static_cast<float>(Index) / CirclePoints;
		Outline.Add(FVector2f(0.5f + 0.46f * FMath::Cos(Angle), 0.5f + 0.46f * FMath::Sin(Angle)));
	}
}

FVector2D SCenizaAbilityDial::ComputeDesiredSize(float) const
{
	return FVector2D(DialSize, DialSize);
}

int32 SCenizaAbilityDial::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const float Left = FMath::Clamp(FractionLeft.Get(0.0f), 0.0f, 1.0f);
	// Custom vertices carry the colour as it is (no sRGB step), so the linear value goes in unchanged.
	const FColor Empty = FLinearColor(0.20f, 0.17f, 0.24f, 1.0f).ToFColor(false);
	const FColor Full = CenizaUi::AccentColor.ToFColor(false);
	Fill(OutDrawElements, LayerId, AllottedGeometry, Outline, Empty);
	if (Left < 1.0f)
	{
		const FSlateRect Clip =
			TransformRect(AllottedGeometry.GetAccumulatedRenderTransform(), FSlateRect(0.0f, DialSize * Left, DialSize, DialSize));
		OutDrawElements.PushClip(FSlateClippingZone(Clip));
		Fill(OutDrawElements, LayerId + 1, AllottedGeometry, Outline, Full);
		OutDrawElements.PopClip();
	}
	TArray<FVector2f> Line;
	Line.Reserve(Outline.Num() + 1);
	for (const FVector2f& Point : Outline)
	{
		Line.Add(Point * DialSize);
	}
	const FVector2f First = Line[0];
	Line.Add(First);
	const bool bReady = Left <= 0.0f;
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(), Line, ESlateDrawEffect::None,
		bReady ? CenizaUi::FrameColor : CenizaUi::TextDimColor, true, bReady ? ReadyOutline : WaitingOutline);
	return LayerId + 3;
}
