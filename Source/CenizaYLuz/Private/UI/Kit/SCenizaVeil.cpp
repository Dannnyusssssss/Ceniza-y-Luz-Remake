#include "SCenizaVeil.h"

#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"

void SCenizaVeil::Construct(const FArguments& InArgs)
{
	Fade = InArgs._Fade;
	Opacity = InArgs._Opacity;
	bOutset = InArgs._Outset;
	const float Pad = CenizaUi::Metric::VeilPadding;
	const FMargin Room = bOutset ? FMargin(0.0f) : Fade;
	ChildSlot.Padding(FMargin(Room.Left + Pad, Room.Top + Pad, Room.Right + Pad, Room.Bottom + Pad))[InArgs._Content.Widget];
}

int32 SCenizaVeil::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const FVector2f ScreenMin(AllottedGeometry.AbsoluteToLocal(MyCullingRect.GetTopLeft()));
	const FVector2f ScreenMax(AllottedGeometry.AbsoluteToLocal(MyCullingRect.GetBottomRight()));

	// A side without a fade reaches the edge of the screen.
	FVector2f Min(Fade.Left > 0.0f ? 0.0f : FMath::Min(0.0f, ScreenMin.X), Fade.Top > 0.0f ? 0.0f : FMath::Min(0.0f, ScreenMin.Y));
	FVector2f Max(
		Fade.Right > 0.0f ? Size.X : FMath::Max(Size.X, ScreenMax.X), Fade.Bottom > 0.0f ? Size.Y : FMath::Max(Size.Y, ScreenMax.Y));
	if (bOutset)
	{
		Min -= FVector2f(Fade.Left, Fade.Top);
		Max += FVector2f(Fade.Right, Fade.Bottom);
	}
	const FVector2f Area = Max - Min;

	// Fading along both axes (words in the middle of the scene, or a corner) is drawn as a mesh.
	if (Fade.Left > 0.0f && (Fade.Right > 0.0f || Fade.Top > 0.0f))
	{
		PaintSoft(OutDrawElements, LayerId, AllottedGeometry, Min, Max, InWidgetStyle.GetColorAndOpacityTint().A);
		return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, bParentEnabled);
	}

	const bool bAlongX = Fade.Left > 0.0f || Fade.Right > 0.0f;
	const float Length = bAlongX ? Area.X : Area.Y;
	const float Before = bAlongX ? Fade.Left : Fade.Top;
	const float After = bAlongX ? Fade.Right : Fade.Bottom;

	const FLinearColor Solid = CenizaUi::Color::Ink(Opacity * InWidgetStyle.GetColorAndOpacityTint().A);
	const auto At = [bAlongX](float Position) { return bAlongX ? FVector2f(Position, 0.0f) : FVector2f(0.0f, Position); };

	// A fade eases in and out (two stops along the way), so the end of the opaque part does not read as an edge.
	TArray<FSlateGradientStop> Stops;
	Stops.Reserve(8);
	const auto AddFade = [&Stops, &At, &Solid](float From, float FadeLength, bool bIn)
	{
		constexpr float Quarter = 0.25f;
		constexpr float Eased = 0.156f;
		const float Shares[] = {0.0f, Quarter, 1.0f - Quarter, 1.0f};
		const float Alphas[] = {0.0f, Eased, 1.0f - Eased, 1.0f};
		for (int32 Index = 0; Index < 4; ++Index)
		{
			FLinearColor Tone = Solid;
			Tone.A *= bIn ? Alphas[Index] : Alphas[3 - Index];
			Stops.Emplace(At(From + FadeLength * Shares[Index]), Tone);
		}
	};
	if (Before > 0.0f)
	{
		AddFade(0.0f, Before, true);
	}
	else
	{
		Stops.Emplace(At(0.0f), Solid);
	}
	if (After > 0.0f)
	{
		AddFade(Length - After, After, false);
	}
	else
	{
		Stops.Emplace(At(Length), Solid);
	}

	// Slate names a gradient after its lines of equal colour: vertical lines make a gradient that changes along X.
	FSlateDrawElement::MakeGradient(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(Area, FSlateLayoutTransform(Min)),
		MoveTemp(Stops), bAlongX ? Orient_Vertical : Orient_Horizontal);

	return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, bParentEnabled);
}

void SCenizaVeil::PaintSoft(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGeometry& AllottedGeometry,
	const FVector2f& Min, const FVector2f& Max, float TintOpacity) const
{
	// A grid of points, each with its own strength. Where two fades meet, the whole part has a round corner and the fade
	// around it is an ellipse, so the veil never reads as a box.
	constexpr int32 Steps = 8;
	constexpr float CornerRadius = 64.0f;
	// The whole part, between the fades. A side without a fade has no corner.
	const FVector2f WholeMin = Min + FVector2f(Fade.Left, Fade.Top);
	const FVector2f WholeMax = Max - FVector2f(Fade.Right, Fade.Bottom);
	const float Radius = FMath::Max(1.0f,
		FMath::Min3(CornerRadius, static_cast<float>(WholeMax.X - WholeMin.X) * 0.5f, static_cast<float>(WholeMax.Y - WholeMin.Y) * 0.5f));

	struct FStop
	{
		float At;
		/** Signed distance past the centre of the corner: negative to the left or above, 0 between corners. */
		float Past;
	};
	const auto Stops = [Radius](float From, float To, float FadeIn, float FadeOut)
	{
		TArray<FStop, TInlineAllocator<4 * (Steps + 1)>> Result;
		const auto Add = [&Result](float Start, float End, float PastStart, float PastEnd)
		{
			for (int32 Step = 0; Step <= Steps; ++Step)
			{
				const float Share = static_cast<float>(Step) / Steps;
				Result.Add({FMath::Lerp(Start, End, Share), FMath::Lerp(PastStart, PastEnd, Share)});
			}
		};
		if (FadeIn > 0.0f)
		{
			Add(From, From + FadeIn, -(Radius + FadeIn), -Radius);
			Add(From + FadeIn, From + FadeIn + Radius, -Radius, 0.0f);
		}
		else
		{
			Result.Add({From, 0.0f});
		}
		if (FadeOut > 0.0f)
		{
			Add(To - FadeOut - Radius, To - FadeOut, 0.0f, Radius);
			Add(To - FadeOut, To, Radius, Radius + FadeOut);
		}
		else
		{
			Result.Add({To, 0.0f});
		}
		return Result;
	};
	const auto Across = Stops(Min.X, Max.X, Fade.Left, Fade.Right);
	const auto Down = Stops(Min.Y, Max.Y, Fade.Top, Fade.Bottom);

	const auto Strength = [this, Radius](float X, float Y)
	{
		const float Distance = FMath::Sqrt(X * X + Y * Y);
		if (Distance <= Radius)
		{
			return 1.0f;
		}
		// Where the veil ends along this direction.
		const float Wide = Radius + (X < 0.0f ? Fade.Left : Fade.Right);
		const float Tall = Radius + (Y < 0.0f ? Fade.Top : Fade.Bottom);
		const float End = Distance / FMath::Sqrt(FMath::Square(X / Wide) + FMath::Square(Y / Tall));
		return FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp((End - Distance) / FMath::Max(End - Radius, 1.0f), 0.0f, 1.0f));
	};

	const FSlateRenderTransform Transform = AllottedGeometry.ToPaintGeometry().GetAccumulatedRenderTransform();
	TArray<FSlateVertex> Vertices;
	Vertices.Reserve(Across.Num() * Down.Num());
	for (const FStop& Row : Down)
	{
		for (const FStop& Column : Across)
		{
			const FLinearColor Tone = CenizaUi::Color::Ink(Opacity * TintOpacity * Strength(Column.Past, Row.Past));
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
				Transform, FVector2f(Column.At, Row.At), FVector2f::ZeroVector, CenizaUi::Color::Vertex(Tone)));
		}
	}
	TArray<SlateIndex> Indexes;
	Indexes.Reserve((Across.Num() - 1) * (Down.Num() - 1) * 6);
	for (int32 Row = 0; Row + 1 < Down.Num(); ++Row)
	{
		for (int32 Column = 0; Column + 1 < Across.Num(); ++Column)
		{
			const SlateIndex Corner = static_cast<SlateIndex>(Row * Across.Num() + Column);
			const SlateIndex Below = static_cast<SlateIndex>(Corner + Across.Num());
			Indexes.Append({Corner, static_cast<SlateIndex>(Corner + 1), Below});
			Indexes.Append({static_cast<SlateIndex>(Corner + 1), static_cast<SlateIndex>(Below + 1), Below});
		}
	}
	const FSlateResourceHandle Plain = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*CenizaUi::Solid());
	FSlateDrawElement::MakeCustomVerts(OutDrawElements, LayerId, Plain, Vertices, Indexes, nullptr, 0, 0);
}
