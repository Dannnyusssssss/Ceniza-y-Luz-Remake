#include "SCenizaBootFade.h"

#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

#include "../CenizaUiStyle.h"
#include "../Kit/SCenizaThread.h"

using namespace CenizaUi;

namespace
{
	/** The longest frame the fade counts: the first ones after loading are long, and must not skip it. */
	constexpr float LongestFrame = 1.0f / 30.0f;
	constexpr int32 FramesHeld = 3;
	constexpr float ThreadLength = 420.0f;
} // namespace

void SCenizaBootFade::Construct(const FArguments& InArgs)
{
	SetVisibility(EVisibility::Collapsed);
	ChildSlot[SNew(SOverlay) + SOverlay::Slot()[SNew(SImage).Image(Solid()).ColorAndOpacity(Color::Ink())] +
			  SOverlay::Slot()
				  .HAlign(HAlign_Center)
				  .VAlign(VAlign_Center)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[SNew(SCenizaThread).Width(ThreadLength)] +
										 SVerticalBox::Slot().AutoHeight().Padding(
											 0.0f, Metric::Gap, 0.0f, 0.0f)[SNew(SCenizaThread).Width(ThreadLength).Spark(false)]]];
}

void SCenizaBootFade::Play()
{
	Elapsed = 0.0f;
	HeldFrames = 0;
	SetColorAndOpacity(FLinearColor::White);
	SetVisibility(EVisibility::HitTestInvisible);
	if (!bPlaying)
	{
		bPlaying = true;
		RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateSP(this, &SCenizaBootFade::Advance));
	}
}

EActiveTimerReturnType SCenizaBootFade::Advance(double CurrentTime, float DeltaTime)
{
	if (HeldFrames < FramesHeld)
	{
		++HeldFrames;
		return EActiveTimerReturnType::Continue;
	}
	Elapsed += FMath::Min(DeltaTime, LongestFrame);
	const float Left = 1.0f - FMath::Clamp(Elapsed / BootFadeSeconds, 0.0f, 1.0f);
	SetColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, Left));
	if (Left > 0.0f)
	{
		return EActiveTimerReturnType::Continue;
	}
	bPlaying = false;
	SetVisibility(EVisibility::Collapsed);
	return EActiveTimerReturnType::Stop;
}
