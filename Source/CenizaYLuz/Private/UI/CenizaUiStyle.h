#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateColor.h"

#include "CenizaSettings.h"

struct FSlateBrush;

/**
 * The one place of the interface's colours, sizes and durations: CenizaUi::Color, ::Metric, ::FMotion and the text styles,
 * used by the pieces in UI/Kit and the screens made of them.
 */
namespace CenizaUi
{
	/** A colour written as in the design (sRGB), in the linear light Slate expects. */
	inline FLinearColor Hex(uint32 Rgb, float Alpha = 1.0f)
	{
		FLinearColor Color =
			FLinearColor::FromSRGBColor(FColor(static_cast<uint8>(Rgb >> 16), static_cast<uint8>(Rgb >> 8), static_cast<uint8>(Rgb)));
		Color.A = Alpha;
		return Color;
	}

	/** The palette. The names in Spanish are the design's. */
	namespace Color
	{
		/** Tinta: veils, fades, text over a light background. */
		inline FLinearColor Ink(float Alpha = 1.0f)
		{
			return Hex(0x14101F, Alpha);
		}
		/** Panel: background of a panel. */
		inline FLinearColor Panel(float Alpha = 0.94f)
		{
			return Hex(0x1E1830, Alpha);
		}
		/** PanelAlto: a row or card inside a panel. */
		inline FLinearColor PanelHigh()
		{
			return Hex(0x2C2444);
		}
		/** Linea: control borders and separators. */
		inline FLinearColor Line(float Alpha = 1.0f)
		{
			return Hex(0x9385B8, Alpha);
		}
		/** Crema: main text. */
		inline FLinearColor Cream(float Alpha = 1.0f)
		{
			return Hex(0xFFF6E4, Alpha);
		}
		/** Bruma: secondary text, only over a panel. */
		inline FLinearColor Mist()
		{
			return Hex(0xD9CEE6);
		}
		/** Apagado: unavailable text, only over a panel. */
		inline FLinearColor Muted()
		{
			return Hex(0xA99FBD);
		}
		/** Luz: focus, sparks, the Blade of Light. */
		inline FLinearColor Light(float Alpha = 1.0f)
		{
			return Hex(0xFFD27A, Alpha);
		}
		inline FLinearColor Alba()
		{
			return Hex(0xB92F4C);
		}
		inline FLinearColor AlbaText()
		{
			return Hex(0xFF9FAE);
		}
		inline FLinearColor AlbaPurple()
		{
			return Hex(0x7B3FA0);
		}
		inline FLinearColor Ciro()
		{
			return Hex(0x2B6CD4);
		}
		inline FLinearColor CiroText()
		{
			return Hex(0x8FE3E6);
		}
		inline FLinearColor CiroTurquoise()
		{
			return Hex(0x35C9C3);
		}
		/** Zone accents: Lumbre, Bosque, Ciénaga and Prisma (the cave). */
		inline FLinearColor ZoneVillage()
		{
			return Hex(0xFFB877);
		}
		inline FLinearColor ZoneWoods()
		{
			return Hex(0xCDE67E);
		}
		inline FLinearColor ZoneSwamp()
		{
			return Hex(0x93DDBB);
		}
		inline FLinearColor ZoneCave()
		{
			return Hex(0xC3B4FF);
		}
		/** The filled quarters of the life pieces. */
		inline FLinearColor Heart()
		{
			return Hex(0xFF9FAE);
		}
		/** Peligro and Bien: states, always with an icon and words. */
		inline FLinearColor Danger()
		{
			return Hex(0xFF9A94);
		}
		inline FLinearColor Good()
		{
			return Hex(0x93E0A3);
		}
		/** A tint that only fades what it is laid over. */
		inline FLinearColor Fade(float Opacity)
		{
			return FLinearColor(1.0f, 1.0f, 1.0f, Opacity);
		}
		/** A tint that darkens a drawing: 1 leaves it as it is. */
		inline FLinearColor Shade(float Amount)
		{
			return FLinearColor(Amount, Amount, Amount, 1.0f);
		}
		/** The colour of a vertex of a shape drawn by hand. */
		inline FColor Vertex(const FLinearColor& Tone)
		{
			return Tone.ToFColor(true);
		}
	} // namespace Color

	/** Sizes in design pixels (1920 x 1080). */
	namespace Metric
	{
		inline constexpr float SafeSide = 96.0f;
		inline constexpr float SafeTop = 54.0f;
		/** Between blocks inside a panel; nothing is boxed inside a box. */
		inline constexpr float Gap = 24.0f;
		inline constexpr float SmallGap = 12.0f;
		inline constexpr float PanelPadding = 32.0f;
		inline constexpr float PanelBorderOpacity = 0.6f;

		/** A row is its text times this, plus twice RowPaddingY. */
		inline constexpr float RowTextFactor = 1.25f;
		inline constexpr float RowPaddingY = 12.0f;
		inline constexpr float RowPaddingX = 20.0f;
		inline constexpr float RowMinWidth = 280.0f;
		/** Room left of every row for the focus mark, so rows stay aligned. */
		inline constexpr float MarkGutter = 40.0f;
		inline constexpr float MarkSize = 32.0f;
		inline constexpr float FocusShift = 16.0f;
		inline constexpr float PressedShift = 8.0f;

		/** The veil: its opaque part covers the text and this much around it; the fade starts after. */
		inline constexpr float VeilPadding = 24.0f;
		inline constexpr float VeilFade = 128.0f;
		inline constexpr float VeilOpacity = 0.80f;
		inline constexpr float TextShadowOffset = 2.0f;
		inline constexpr float TextShadowOpacity = 0.8f;

		/**
		 * The solid Tinta ring of what stands straight over the scene while playing (no veil there): its thickness grows with
		 * the text, within these, in design pixels.
		 */
		inline constexpr float OutlinePerTextPx = 1.0f / 16.0f;
		inline constexpr int32 MinOutline = 2;
		inline constexpr int32 MaxOutline = 3;

		inline constexpr float ScrollBarWidth = 12.0f;
		inline constexpr float ScrollBarSpacing = 16.0f;
		inline constexpr float ScrollThumbMin = 64.0f;
		inline constexpr float ScrollFade = 48.0f;
		inline constexpr float ScrollArrowSize = 32.0f;

		inline constexpr float ThreadHeight = 16.0f;
		inline constexpr float ActionGap = 40.0f;
		inline constexpr float ModalWidth = 720.0f;
		inline constexpr float ModalDimOpacity = 0.6f;

		/** The title menu: its column, the veil behind it (solid up to its first mark, gone at the second) and the logo. */
		inline constexpr float MenuColumnWidth = 640.0f;
		inline constexpr float MenuVeilSolid = 760.0f;
		inline constexpr float MenuVeilEnd = 920.0f;
		/** Width of the logo over its height. */
		inline constexpr float LogoAspect = 3.2f;
		/** The notice of the first start, and the veil over the whole scene behind it. */
		inline constexpr float NoticeWidth = 1080.0f;
		inline constexpr float NoticeDimOpacity = 0.45f;
		inline constexpr float CreditsWidth = 960.0f;
		/** Paragraph line height, in text sizes. */
		inline constexpr float LineHeight = 1.5f;
	} // namespace Metric

	/** Durations in seconds of real time, with and without "Reduce motion". */
	struct FMotion
	{
		float Focus = 0.10f;
		float Open = 0.20f;
		float Close = 0.15f;
		float Tab = 0.15f;
		/** How far a panel travels while it fades in or out. */
		float Slide = 24.0f;
	};

	FMotion GetMotion(bool bReduceMotion);

	/** Seconds: the fade from Tinta when the title appears, and how long the reminder of the notice stays. */
	inline constexpr float BootFadeSeconds = 0.8f;
	inline constexpr float BriefNoticeSeconds = 6.0f;
	/** Seconds the screen of a defeat takes to appear (at once with "Reduce motion"). */
	inline constexpr float DeathFadeSeconds = 0.8f;

	/** Height of the logo of the title, in design pixels: the larger the text, the less room it takes. */
	float LogoHeight(Ceniza::ETextSize Size);

	/** The text styles of the design; each has its own size for each text size setting (not one multiplier). */
	enum class ETextStyle : uint8
	{
		Zone,
		Title,
		Character,
		Button,
		Body,
		Data,
		Label,
		Count
	};

	/** Height of a style in design pixels. */
	float TextPx(ETextStyle Style, Ceniza::ETextSize Size);

	/** The font of a style: Philosopher for Zone, Title and Character; Atkinson Hyperlegible Next for the rest. */
	FSlateFontInfo TextFont(ETextStyle Style, Ceniza::ETextSize Size);

	/** Thickness of the ring of a text of this height (or of a drawing that goes with it). */
	int32 OutlineFor(float TextHeightPx);

	/** The font of a style ringed in solid Tinta, for words straight over the scene. */
	FSlateFontInfo OutlinedFont(ETextStyle Style, Ceniza::ETextSize Size);

	/** Least height of a button or row. */
	float RowHeight(Ceniza::ETextSize Size);

	/** A plain white box; tint it with the border's colour. */
	const FSlateBrush* Solid();

} // namespace CenizaUi
