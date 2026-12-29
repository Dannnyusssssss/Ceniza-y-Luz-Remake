#include "CenizaHud.h"

#include "CenizaCombatKit.h"
#include "CenizaHudParts.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaTextSubsystem.h"
#include "HAL/PlatformTime.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"

#include "Kit/SCenizaArt.h"
#include "SCenizaCharges.h"
#include "SCenizaCounterBar.h"

using namespace Ceniza;
using namespace CenizaUi;
using namespace CenizaHudParts;

/*
 * What a fight puts beside the abilities: the charges of Light as diamonds beside the dial of the Pulse, and the
 * counter-attack with the time it still waits.
 */

namespace
{
	/** Sizes over the height of the Label text. */
	constexpr float DiamondShare = 1.25f;
	constexpr float CounterIconShare = 2.0f;
	constexpr float CounterBarShare = 7.0f;
	constexpr float CounterBarHeight = 16.0f;
} // namespace

void FCenizaHud::RefreshCombat(double Now)
{
	const ACenizaPlayerCharacter* Hero = GetHero();
	const UCenizaTextSubsystem* Texts = GetTexts();
	const FSettings* Settings = GetSettings();
	if (!Hero || !Texts || !Settings)
	{
		Pips = FChargePips();
		CounterShare = 0.0f;
		return;
	}
	const FCombatKit& Fight = Hero->GetCombatKit();
	const FPulseCharges& Charges = Fight.GetCharges();
	const FChargePips Shown = GetChargePips(Abilities[0].bShown, Charges.Get(), Charges.GetMax(), Fight.IsInCombat());
	if (Shown.Filled != Pips.Filled || Shown.Count != Pips.Count)
	{
		ChargesLabel = FText::Format(Texts->Get(TEXT("Hud.Charges")), Texts->Number(Shown.Filled), Texts->Number(Shown.Count));
	}
	Pips = Shown;
	DryStrength = DryCue.Update(Charges.GetDryShots(), Now, Settings->bReduceMotion || Settings->bReduceFlashing);
	CounterShare = Fight.IsCounterReady() ? static_cast<float>(Fight.GetCounterFractionLeft()) : 0.0f;
}

TSharedRef<SWidget> FCenizaHud::MakeCharges()
{
	const float Height = TextPx(ETextStyle::Label, Kit.TextSize) * DiamondShare;
	const TSharedRef<SCenizaCharges> Diamonds = SNew(SCenizaCharges)
													.Count_Lambda([this]() { return Pips.Count; })
													.Filled_Lambda([this]() { return Pips.Filled; })
													.Pulse_Lambda([this]() { return DryStrength; })
													.Height(Height);
#if WITH_ACCESSIBILITY
	// A screen reader reads how many there are, not the shapes.
	Diamonds->SetAccessibleBehavior(EAccessibleBehavior::Custom, TAttribute<FText>::CreateLambda([this]() { return ChargesLabel; }));
#endif
	return Diamonds;
}

TSharedRef<SWidget> FCenizaHud::MakeCounter()
{
	const float Text = TextPx(ETextStyle::Label, Kit.TextSize);
	const float Ring = static_cast<float>(OutlineFor(Text));
	const TSharedRef<SWidget> Words =
		SNew(SVerticalBox) +
		SVerticalBox::Slot().AutoHeight()[Line(Kit, ETextStyle::Label,
			TAttribute<FText>::CreateLambda([this]() { return GetTexts() ? GetTexts()->Get(TEXT("Hud.Counter")) : FText::GetEmpty(); }),
			Color::Light())] +
		SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[SNew(SCenizaCounterBar)
				.Share_Lambda([this]() { return CounterShare; })
				.Width(Text * CounterBarShare)
				.Height(CounterBarHeight)];
	return SNew(SBox).Visibility_Lambda(
		[this]()
		{
			return CounterShare > 0.0f ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
		})[SNew(SHorizontalBox) +
		   SHorizontalBox::Slot().AutoWidth().VAlign(
			   VAlign_Center)[SNew(SCenizaArt).Art(CenizaUiArt::EArt::Counter).Side(Text * CounterIconShare).Ring(Ring)] +
		   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Metric::SmallGap, 0.0f, 0.0f, 0.0f)[Words]];
}
