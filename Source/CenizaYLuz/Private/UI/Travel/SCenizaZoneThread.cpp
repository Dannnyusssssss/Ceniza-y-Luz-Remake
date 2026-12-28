#include "SCenizaZoneThread.h"

#include "Rendering/DrawElements.h"

#include "../Kit/CenizaUiArt.h"

namespace
{
	constexpr float Height = 56.0f;
	constexpr float StrokeWidth = 3.0f;
	constexpr float EmberSize = 12.0f;
	constexpr float FireflySize = 10.0f;
	constexpr float HaloSize = 24.0f;
	/** Between the main thread and its echo. */
	constexpr float EchoGap = 12.0f;
	constexpr float FacetHalf = 5.0f;
	constexpr float FacetCut = 9.0f;

	/** Ease out: fast at first, settling at the end. */
	float Settle(float Share)
	{
		const float Left = 1.0f - FMath::Clamp(Share, 0.0f, 1.0f);
		return 1.0f - Left * Left;
	}
} // namespace

namespace CenizaTravelUi
{
	FCenizaZoneLook LookOf(FName Zone)
	{
		using namespace CenizaUi;
		if (Zone == TEXT("Lumbre"))
		{
			return {Color::ZoneVillage(), ECenizaZoneGesture::Ember};
		}
		if (Zone == TEXT("Bosque"))
		{
			return {Color::ZoneWoods(), ECenizaZoneGesture::Fireflies};
		}
		if (Zone == TEXT("Cienaga"))
		{
			return {Color::ZoneSwamp(), ECenizaZoneGesture::Echo};
		}
		if (Zone == TEXT("Cueva"))
		{
			return {Color::ZoneCave(), ECenizaZoneGesture::Facets};
		}
		return {Color::Light(), ECenizaZoneGesture::Plain};
	}
} // namespace CenizaTravelUi

void SCenizaZoneThread::Construct(const FArguments& InArgs)
{
	Look = InArgs._Look;
	Growth = InArgs._Growth;
	bStill = InArgs._Still;
	Width = InArgs._Width;
}

FVector2D SCenizaZoneThread::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	return FVector2D(Width, Height);
}

int32 SCenizaZoneThread::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const float Opacity = InWidgetStyle.GetColorAndOpacityTint().A;
	const float Grown = bStill ? 1.0f : Settle(Growth.Get());
	const float Middle = Size.Y * 0.5f;
	const float Half = Size.X * 0.5f;

	const auto Tint = [Opacity](FLinearColor Color, float Alpha = 1.0f)
	{
		Color.A *= Opacity * Alpha;
		return Color;
	};
	const auto Stroke = [&](float From, float To, float Y, float Alpha, float Thick)
	{
		if (To > From)
		{
			CenizaUiArt::PaintSolid(OutDrawElements, LayerId, AllottedGeometry, FVector2f(From, Y - Thick * 0.5f),
				FVector2f(To - From, Thick), Tint(Look.Accent, Alpha));
		}
	};
	const auto Draw = [&](CenizaUiArt::EArt Art, const FVector2f& Centre, float Side, const FLinearColor& Color, int32 Over)
	{
		CenizaUiArt::Paint(
			OutDrawElements, LayerId + Over, AllottedGeometry, Centre - FVector2f(Side, Side) * 0.5f, FVector2f(Side, Side), Art, Color);
	};
	const float Spark = CenizaUi::Metric::MarkSize;
	// The spark is where the two halves meet: it comes as they arrive.
	const float Join = FMath::Clamp((Grown - 0.75f) * 4.0f, 0.0f, 1.0f);

	if (Look.Gesture == ECenizaZoneGesture::Facets)
	{
		// Three segments of crystal that start out of line and settle into one.
		const float Starts[] = {0.0f, 0.34f, 0.68f};
		const float Offsets[] = {-12.0f, 14.0f, -10.0f};
		TArray<FVector2f> Points;
		Points.Reserve(7);
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const float From = Starts[Index] * Size.X;
			const float To = From + Size.X * 0.32f;
			const float Y = Middle + Offsets[Index] * (1.0f - Grown);
			Points.Reset();
			Points.Add(FVector2f(From, Y));
			Points.Add(FVector2f(From + FacetCut, Y - FacetHalf));
			Points.Add(FVector2f(To - FacetCut, Y - FacetHalf));
			Points.Add(FVector2f(To, Y));
			Points.Add(FVector2f(To - FacetCut, Y + FacetHalf));
			Points.Add(FVector2f(From + FacetCut, Y + FacetHalf));
			Points.Add(FVector2f(From, Y));
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None,
				Tint(Look.Accent, 0.35f + 0.65f * Grown), true, 2.0f);
		}
		Draw(CenizaUiArt::EArt::Spark, FVector2f(Half, Middle), Spark, Tint(Look.Accent, Join), 1);
		return LayerId + 1;
	}

	const float Reach = (Half - Spark * 0.5f) * Grown;
	Stroke(0.0f, Reach, Middle, 1.0f, StrokeWidth);
	Stroke(Size.X - Reach, Size.X, Middle, 1.0f, StrokeWidth);
	Draw(CenizaUiArt::EArt::Spark, FVector2f(Half, Middle), Spark, Tint(Look.Accent, Join), 1);

	if (Look.Gesture == ECenizaZoneGesture::Ember)
	{
		for (const float X : {EmberSize * 0.5f, Size.X - EmberSize * 0.5f})
		{
			Draw(CenizaUiArt::EArt::PadButtonFill, FVector2f(X, Middle), EmberSize * 2.0f, Tint(Look.Accent, 0.30f), 1);
			Draw(CenizaUiArt::EArt::PadButtonFill, FVector2f(X, Middle), EmberSize, Tint(CenizaUi::Color::Light()), 2);
		}
	}
	else if (Look.Gesture == ECenizaZoneGesture::Fireflies)
	{
		const float At[] = {0.20f, 0.67f, 0.83f};
		const float Falls[] = {20.0f, 24.0f, 16.0f};
		for (int32 Index = 0; Index < 3; ++Index)
		{
			// One after another; each comes down once and stays resting on the thread.
			const float Share = bStill ? 1.0f : FMath::Clamp(Growth.Get() * 1.8f - 0.4f * Index, 0.0f, 1.0f);
			const FVector2f Where(At[Index] * Size.X, Middle - FireflySize * 0.6f - Falls[Index] * (1.0f - Settle(Share)));
			Draw(CenizaUiArt::EArt::PadButtonFill, Where, HaloSize, Tint(Look.Accent, 0.22f * Share), 1);
			Draw(CenizaUiArt::EArt::PadButtonFill, Where, FireflySize, Tint(Look.Accent, Share), 2);
		}
	}
	else if (Look.Gesture == ECenizaZoneGesture::Echo)
	{
		// The echo drops away as the thread grows and comes back to join it. Still, it stays faint beside the thread.
		const float Time = bStill ? 0.5f : FMath::Clamp(Growth.Get(), 0.0f, 1.0f);
		const float Apart = bStill ? 1.0f : FMath::Sin(Time * UE_PI);
		const float Y = Middle + EchoGap * Apart;
		if (Apart > 0.05f)
		{
			Stroke(Size.X * 0.06f, Reach, Y, 0.45f, 2.0f);
			Stroke(Size.X - Reach, Size.X * 0.94f, Y, 0.45f, 2.0f);
		}
	}
	return LayerId + 2;
}
