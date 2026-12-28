#include "CenizaUiStyle.h"

#include "Brushes/SlateColorBrush.h"
#include "Engine/Font.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "UObject/Package.h"

namespace CenizaUi
{
	namespace
	{
		constexpr int32 StyleCount = static_cast<int32>(ETextStyle::Count);
		constexpr int32 SizeCount = 3;

		/** Design pixels per style and text size (Normal, Large, Extra large). */
		constexpr float StylePx[StyleCount][SizeCount] = {
			{84.0f, 92.0f, 100.0f}, // Zone
			{56.0f, 62.0f, 68.0f},	// Title
			{48.0f, 54.0f, 60.0f},	// Character
			{32.0f, 40.0f, 48.0f},	// Button
			{26.0f, 34.0f, 44.0f},	// Body
			{26.0f, 34.0f, 44.0f},	// Data
			{22.0f, 30.0f, 40.0f},	// Label
		};

		/** Slate sizes fonts in points at 96 dots per inch: a design pixel is three quarters of a point. */
		constexpr float PointsPerPixel = 0.75f;

		const TCHAR* const TitleFontPath = TEXT("/Game/UI/Fonts/F_Titulo.F_Titulo");
		const TCHAR* const TextFontPath = TEXT("/Game/UI/Fonts/F_Texto.F_Texto");

		/** Loaded once and kept for the whole run: font infos inside widgets do not hold on to their asset. */
		const UFont* LoadKeptFont(const TCHAR* Path)
		{
			UFont* Loaded = LoadObject<UFont>(nullptr, Path);
			if (Loaded)
			{
				Loaded->AddToRoot();
			}
			return Loaded;
		}
	} // namespace

	FMotion GetMotion(bool bReduceMotion)
	{
		FMotion Motion;
		if (bReduceMotion)
		{
			// The focus still moves aside, at once; panels only fade.
			Motion.Focus = 0.0f;
			Motion.Open = 0.15f;
			Motion.Tab = 0.0f;
			Motion.Slide = 0.0f;
		}
		return Motion;
	}

	float LogoHeight(Ceniza::ETextSize Size)
	{
		constexpr float Heights[SizeCount] = {200.0f, 170.0f, 140.0f};
		return Heights[FMath::Clamp(static_cast<int32>(Size), 0, SizeCount - 1)];
	}

	float TextPx(ETextStyle Style, Ceniza::ETextSize Size)
	{
		const int32 Row = FMath::Clamp(static_cast<int32>(Style), 0, StyleCount - 1);
		const int32 Column = FMath::Clamp(static_cast<int32>(Size), 0, SizeCount - 1);
		return StylePx[Row][Column];
	}

	FSlateFontInfo TextFont(ETextStyle Style, Ceniza::ETextSize Size)
	{
		static const UFont* const TitleFont = LoadKeptFont(TitleFontPath);
		static const UFont* const BodyFont = LoadKeptFont(TextFontPath);

		const bool bTitle = Style == ETextStyle::Zone || Style == ETextStyle::Title || Style == ETextStyle::Character;
		const UFont* Font = bTitle ? TitleFont : BodyFont;
		const FName Typeface = bTitle ? TEXT("Bold") : (Style == ETextStyle::Body ? TEXT("Regular") : TEXT("SemiBold"));
		const float Points = TextPx(Style, Size) * PointsPerPixel;
		if (!Font)
		{
			// Missing assets must not leave the screen without words.
			FSlateFontInfo Fallback = FCoreStyle::GetDefaultFontStyle("Regular", 12);
			Fallback.Size = Points;
			return Fallback;
		}
		return FSlateFontInfo(Font, Points, Typeface);
	}

	float RowHeight(Ceniza::ETextSize Size)
	{
		return TextPx(ETextStyle::Button, Size) * Metric::RowTextFactor + 2.0f * Metric::RowPaddingY;
	}

	FSlateFontInfo Font(int32 Size, bool bBold)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	}

	const FSlateBrush* Solid()
	{
		return FCoreStyle::Get().GetBrush("WhiteBrush");
	}

	const FScrollBarStyle& ScrollBarStyle()
	{
		static const FScrollBarStyle Style = []
		{
			const FSlateColorBrush Track(ScrollTrackColor);
			const FSlateColorBrush Thumb(ScrollThumbColor);
			const FSlateColorBrush Held(ScrollThumbHeldColor);
			return FScrollBarStyle()
				.SetVerticalBackgroundImage(Track)
				.SetVerticalTopSlotImage(Track)
				.SetVerticalBottomSlotImage(Track)
				.SetNormalThumbImage(Thumb)
				.SetHoveredThumbImage(Held)
				.SetDraggedThumbImage(Held);
		}();
		return Style;
	}
} // namespace CenizaUi
