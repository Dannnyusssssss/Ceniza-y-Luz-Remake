#include "SCenizaReminder.h"

#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

#include "../Kit/SCenizaVeil.h"

using namespace CenizaUi;

namespace
{
	/** The longest frame counted, so a hitch while loading does not eat the line. */
	constexpr float LongestFrame = 0.1f;
	constexpr float Width = 680.0f;
	constexpr float Fade = 96.0f;
} // namespace

void SCenizaReminder::Construct(const FArguments& InArgs)
{
	InView = InArgs._InView;
	SetVisibility(TAttribute<EVisibility>::CreateLambda(
		[this]() { return bUp && InView.Get(true) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }));
}

void SCenizaReminder::Show(const FCenizaKit& Kit, const FText& Words)
{
	const TSharedRef<STextBlock> Line = CenizaKit::Text(Kit, ETextStyle::Label, Words, Color::Cream(), true);
	Line->SetAutoWrapText(false);
	Line->SetWrapTextAt(Width);
	Line->SetJustification(ETextJustify::Right);

	// The veil reaches the top and right edges and fades to the left and downwards.
	ChildSlot.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)[SNew(SCenizaVeil)
				.Outset(true)
				.Fade(FMargin(Fade))[SNew(SBox).Padding(
					FMargin(0.0f, Metric::SafeTop - Metric::VeilPadding, Metric::SafeSide - Metric::VeilPadding, 0.0f))[Line]]];
	Shown = 0.0f;
	bUp = true;
	if (!bTimer)
	{
		bTimer = true;
		RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateSP(this, &SCenizaReminder::Count));
	}
}

void SCenizaReminder::Hide()
{
	bUp = false;
}

EActiveTimerReturnType SCenizaReminder::Count(double CurrentTime, float DeltaTime)
{
	Shown += FMath::Min(DeltaTime, LongestFrame);
	if (bUp && Shown < BriefNoticeSeconds)
	{
		return EActiveTimerReturnType::Continue;
	}
	bUp = false;
	bTimer = false;
	return EActiveTimerReturnType::Stop;
}
