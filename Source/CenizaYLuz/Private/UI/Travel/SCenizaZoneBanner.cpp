#include "SCenizaZoneBanner.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "../Kit/SCenizaVeil.h"
#include "SCenizaZoneThread.h"

using namespace CenizaUi;

namespace
{
	/** Where the name sits, as a share of the height of the screen. */
	constexpr float NameHeight = 0.22f;
	/** The fade of the veil, sideways and up and down. */
	constexpr float FadeSide = 160.0f;
	constexpr float FadeTop = 96.0f;
	constexpr float NameWrap = 1400.0f;
	constexpr float SubtitleWrap = 1000.0f;
	/** From the top of the name's line to its middle, in text sizes. */
	constexpr float NameMiddle = 0.65f;

	TSharedRef<SWidget> Words(const FCenizaKit& Kit, ETextStyle Style, const FText& Content, float Wrap)
	{
		return SNew(STextBlock)
			.Text(Content)
			.Font(TextFont(Style, Kit.TextSize))
			.ColorAndOpacity(Color::Cream())
			.ShadowOffset(FVector2D(0.0, Metric::TextShadowOffset))
			.ShadowColorAndOpacity(Color::Ink(Metric::TextShadowOpacity))
			.Justification(ETextJustify::Center)
			.WrapTextAt(Wrap);
	}
} // namespace

void SCenizaZoneBanner::Construct(const FArguments& InArgs, const FCenizaKit& Kit)
{
	Alpha = InArgs._Alpha;
	SetVisibility(EVisibility::HitTestInvisible);
	const float Up = FadeTop + Metric::VeilPadding + TextPx(ETextStyle::Zone, Kit.TextSize) * NameMiddle;

	const TSharedRef<SVerticalBox> Column =
		SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(Kit, ETextStyle::Zone, InArgs._Name, NameWrap)] +
		SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.0f, Metric::SmallGap)
				[SNew(SCenizaZoneThread).Look(CenizaTravelUi::LookOf(InArgs._Zone)).Growth(InArgs._Growth).Still(Kit.bReduceMotion)] +
		SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(Kit, ETextStyle::Body, InArgs._Subtitle, SubtitleWrap)];

	ChildSlot[SNew(SConstraintCanvas) +
			  SConstraintCanvas::Slot()
				  .Anchors(FAnchors(0.5f, NameHeight))
				  .Alignment(FVector2D(0.5, 0.0))
				  .Offset(FMargin(0.0f, -Up, 0.0f, 0.0f))
				  .AutoSize(true)[SNew(SBorder)
						  .BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
						  .Padding(0.0f)
						  .ColorAndOpacity_Lambda([this]() { return FLinearColor(1.0f, 1.0f, 1.0f, Alpha.Get()); })[SNew(SCenizaVeil)
								  .Fade(FMargin(FadeSide, FadeTop))[Column]]]];
}
