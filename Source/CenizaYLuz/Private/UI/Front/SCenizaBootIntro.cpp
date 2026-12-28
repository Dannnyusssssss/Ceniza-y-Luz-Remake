#include "SCenizaBootIntro.h"

#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"

#include "../CenizaUiStyle.h"
#include "../Kit/CenizaUiArt.h"

using namespace CenizaUi;

namespace
{
	constexpr int32 FramesHeld = 3;
	constexpr int32 FlakeCount = 36;
	/** The same flakes every time. */
	constexpr int32 FlakeSeed = 1807;
	/** Width of the logotype, in design pixels, and at most this share of the screen. */
	constexpr float LogoWidth = 960.0f;
	constexpr float LogoScreenShare = 0.72f;
	/** Where the spark of the logotype is inside its picture, and the sizes around it for a logotype LogoWidth wide. */
	const FVector2f SparkAt(0.922f, 0.475f);
	constexpr float SparkSize = 72.0f;
	constexpr float HaloRadius = 130.0f;
	constexpr float HaloStrength = 0.34f;
	constexpr int32 HaloPoints = 32;
	constexpr float FlakeStrength = 0.75f;

	using FVertices = TArray<FSlateVertex>;

	void Add(FVertices& Vertices, const FSlateRenderTransform& Transform, const FVector2f& At, const FLinearColor& Tone)
	{
		Vertices.Add(
			FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, At, FVector2f::ZeroVector, CenizaUi::Color::Vertex(Tone)));
	}

	void Draw(FSlateWindowElementList& Out, int32 Layer, const FVertices& Vertices, const TArray<SlateIndex>& Indices)
	{
		const FSlateResourceHandle Plain = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Solid());
		FSlateDrawElement::MakeCustomVerts(Out, Layer, Plain, Vertices, Indices, nullptr, 0, 0);
	}
} // namespace

void SCenizaBootIntro::Construct(const FArguments& InArgs)
{
	SetVisibility(EVisibility::Collapsed);
	FRandomStream Random(FlakeSeed);
	Flakes.Reserve(FlakeCount);
	for (int32 Index = 0; Index < FlakeCount; ++Index)
	{
		FFlake& Flake = Flakes.AddDefaulted_GetRef();
		// Most of them where the logotype's own ash is: over its right half, going up and away.
		Flake.Start = FVector2f(Random.FRandRange(0.30f, 0.95f), Random.FRandRange(-0.15f, 0.85f));
		Flake.Travel = FVector2f(Random.FRandRange(0.02f, 0.11f), Random.FRandRange(-0.45f, -0.10f));
		Flake.Size = Random.FRandRange(3.0f, 8.0f);
		Flake.bGlowing = Random.FRand() < 0.25f;
	}
}

void SCenizaBootIntro::Play(const Ceniza::FBootIntroOptions& Options, FSimpleDelegate InOnDone)
{
	OnDone = MoveTemp(InOnDone);
	Intro.Start(Options);
	HeldFrames = 0;
	// It takes the pointer, so nothing behind answers to it.
	SetVisibility(EVisibility::Visible);
	if (!bTimer)
	{
		bTimer = true;
		RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateSP(this, &SCenizaBootIntro::Advance));
	}
}

EActiveTimerReturnType SCenizaBootIntro::Advance(double CurrentTime, float DeltaTime)
{
	Invalidate(EInvalidateWidgetReason::Paint);
	if (HeldFrames < FramesHeld && !Intro.WasSkipped())
	{
		++HeldFrames;
		return EActiveTimerReturnType::Continue;
	}
	Intro.Advance(DeltaTime);
	if (Intro.IsRunning())
	{
		return EActiveTimerReturnType::Continue;
	}
	bTimer = false;
	Close();
	return EActiveTimerReturnType::Stop;
}

void SCenizaBootIntro::Close()
{
	SetVisibility(EVisibility::Collapsed);
	const FSimpleDelegate Done = OnDone;
	OnDone.Unbind();
	Done.ExecuteIfBound();
}

#if !UE_BUILD_SHIPPING
void SCenizaBootIntro::DebugHold(const Ceniza::FBootIntroOptions& Options, double Seconds)
{
	OnDone.Unbind();
	Intro.Start(Options);
	if (Seconds < 0.0)
	{
		SetVisibility(EVisibility::Collapsed);
		return;
	}
	for (double Left = Seconds; Left > 0.0 && Intro.IsRunning(); Left -= 0.01)
	{
		Intro.Advance(FMath::Min(Left, 0.01));
	}
	SetVisibility(EVisibility::Visible);
	Invalidate(EInvalidateWidgetReason::Paint);
}
#endif

FCursorReply SCenizaBootIntro::OnCursorQuery(const FGeometry& MyGeometry, const FPointerEvent& CursorEvent) const
{
	return FCursorReply::Cursor(EMouseCursor::None);
}

int32 SCenizaBootIntro::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const Ceniza::FBootIntroFrame Shown = Intro.Evaluate();
	const float Alpha = Shown.Layer * InWidgetStyle.GetColorAndOpacityTint().A;
	const FVector2f Screen(AllottedGeometry.GetLocalSize());
	CenizaUiArt::PaintSolid(OutDrawElements, LayerId, AllottedGeometry, FVector2f::ZeroVector, Screen, Color::Ink(Alpha));

	const float Width = FMath::Min(LogoWidth, Screen.X * LogoScreenShare);
	const float Scale = Width / LogoWidth;
	const FVector2f Box(Width, Width / Metric::LogoAspect);
	const FVector2f Corner = (Screen - Box) * 0.5f;
	CenizaUiArt::Paint(
		OutDrawElements, LayerId + 1, AllottedGeometry, Corner, Box, CenizaUiArt::EArt::Logo, CenizaUi::Color::Fade(Shown.Logo * Alpha));

	const FSlateRenderTransform Transform = AllottedGeometry.ToPaintGeometry().GetAccumulatedRenderTransform();
	// The flakes: little lozenges, all in one piece. They come with the logotype.
	const float FlakeAlpha = FlakeStrength * Shown.Ash * FMath::Min(1.0f, Shown.Logo * 4.0f) * Alpha;
	if (FlakeAlpha > 0.0f)
	{
		FVertices Vertices;
		TArray<SlateIndex> Indices;
		Vertices.Reserve(Flakes.Num() * 4);
		Indices.Reserve(Flakes.Num() * 6);
		for (const FFlake& Flake : Flakes)
		{
			const FVector2f At = Corner + (Flake.Start + Flake.Travel * Shown.Drift) * Box;
			const FLinearColor Tone = Flake.bGlowing ? Color::Light(FlakeAlpha) : Color::Line(FlakeAlpha);
			const float Half = Flake.Size * Scale;
			const SlateIndex First = static_cast<SlateIndex>(Vertices.Num());
			Add(Vertices, Transform, At + FVector2f(0.0f, -Half), Tone);
			Add(Vertices, Transform, At + FVector2f(Half * 0.7f, 0.0f), Tone);
			Add(Vertices, Transform, At + FVector2f(0.0f, Half), Tone);
			Add(Vertices, Transform, At + FVector2f(-Half * 0.7f, 0.0f), Tone);
			Indices.Append({First, static_cast<SlateIndex>(First + 1), static_cast<SlateIndex>(First + 2)});
			Indices.Append({First, static_cast<SlateIndex>(First + 2), static_cast<SlateIndex>(First + 3)});
		}
		Draw(OutDrawElements, LayerId + 2, Vertices, Indices);
	}

	const FVector2f Spark = Corner + SparkAt * Box;
	if (Shown.Halo > 0.0f)
	{
		// A soft round glow: full in the middle, nothing at the rim.
		FVertices Vertices;
		TArray<SlateIndex> Indices;
		Vertices.Reserve(HaloPoints + 1);
		Indices.Reserve(HaloPoints * 3);
		Add(Vertices, Transform, Spark, Color::Light(HaloStrength * Shown.Halo * Alpha));
		for (int32 Point = 0; Point < HaloPoints; ++Point)
		{
			const float Angle = 2.0f * UE_PI * static_cast<float>(Point) / HaloPoints;
			Add(Vertices, Transform, Spark + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * HaloRadius * Scale, Color::Light(0.0f));
		}
		for (int32 Point = 0; Point < HaloPoints; ++Point)
		{
			Indices.Append({0, static_cast<SlateIndex>(1 + Point), static_cast<SlateIndex>(1 + (Point + 1) % HaloPoints)});
		}
		Draw(OutDrawElements, LayerId + 3, Vertices, Indices);
	}
	if (Shown.Spark > 0.0f)
	{
		const FVector2f Size(SparkSize * Scale, SparkSize * Scale);
		CenizaUiArt::Paint(OutDrawElements, LayerId + 4, AllottedGeometry, Spark - Size * 0.5f, Size, CenizaUiArt::EArt::Spark,
			Color::Cream(Shown.Spark * Alpha));
	}
	return LayerId + 5;
}
