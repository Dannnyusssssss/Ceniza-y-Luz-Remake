#include "CenizaHud.h"

#include "CenizaHudParts.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTravelSubsystem.h"
#include "CenizaWorld.h"
#include "SCenizaAbilityDial.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"

using namespace Ceniza;
using namespace CenizaHudParts;

/* The HUD of the adventure: sparks, what the interaction would do, the messages, the objective and the abilities. */

namespace
{
	/** How long a message of the zone stays, in seconds. */
	constexpr double ZoneNoticeSeconds = 6.0;
	/** The objective wraps at this width, in design pixels. */
	constexpr float ObjectiveWrapWidth = 460.0f;
} // namespace

FText FCenizaHud::GetSparksText() const
{
	const UCenizaZoneSubsystem* Zone = GetZone();
	const UCenizaTextSubsystem* Texts = TextsOf(Controller);
	if (!Zone || !Texts)
	{
		return FText::GetEmpty();
	}
	return FText::Format(FText::FromString(TEXT("{0}: {1}")), Texts->Get(TEXT("Hud.Sparks")), FText::AsNumber(Zone->GetSparks()));
}

EVisibility FCenizaHud::GetPromptVisibility() const
{
	const UCenizaZoneSubsystem* Zone = GetZone();
	return Zone && !Zone->GetPrompt().Key.IsNone() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

FText FCenizaHud::GetPromptText()
{
	const UCenizaZoneSubsystem* Zone = GetZone();
	const UCenizaTextSubsystem* Texts = TextsOf(Controller);
	const UGameInstance* Instance = Controller.GetGameInstance();
	const UCenizaSettingsSubsystem* Settings = Instance ? Instance->GetSubsystem<UCenizaSettingsSubsystem>() : nullptr;
	if (!Zone || !Texts || !Settings)
	{
		return FText::GetEmpty();
	}
	const FCenizaZonePrompt& Prompt = Zone->GetPrompt();
	const bool bGamepad = Texts->IsUsingGamepad();
	const int32 Slot = bGamepad ? KeyboardSlotCount : 0;
	const FString& Bound = Settings->GetSettings().Bindings.Get(EGameAction::Interact).Slots[Slot];
	if (!(Prompt == ShownPrompt) || bGamepad != bShownGamepad || Bound != ShownPromptKeys || PromptText.IsEmpty())
	{
		ShownPrompt = Prompt;
		bShownGamepad = bGamepad;
		ShownPromptKeys = Bound;
		FText Action = Prompt.Key.IsNone() ? FText::GetEmpty() : Texts->Get(Prompt.Key);
		if (!Prompt.ArgKey.IsNone())
		{
			Action = FText::Format(Action, Texts->Get(Prompt.ArgKey));
		}
		// Where an exit leads is only said: there is no key to press.
		PromptText =
			Prompt.bPlain ? Action : FText::Format(Texts->Get(TEXT("Prompt.Press")), Texts->GetWithKeys(TEXT("Prompt.Key")), Action);
	}
	return PromptText;
}

void FCenizaHud::TakeZoneMessages()
{
	// A journey that failed says so as soon as the player is back.
	UCenizaTravelSubsystem* Journeys = GetJourneys();
	FText Failure;
	if (Journeys && Journeys->TakeNotice(Failure))
	{
		AddNotice(Failure, ZoneNoticeSeconds);
	}
	UCenizaZoneSubsystem* Zone = GetZone();
	const UCenizaTextSubsystem* Texts = TextsOf(Controller);
	FZoneMessage Message;
	while (Zone && Texts && Zone->PopMessage(Message))
	{
		FText Text = Texts->GetWithKeys(Message.Key);
		if (Message.Numbers.Num() == 1)
		{
			Text = FText::Format(Text, FText::AsNumber(Message.Numbers[0]));
		}
		else if (Message.Numbers.Num() > 1)
		{
			Text = FText::Format(Text, FText::AsNumber(Message.Numbers[0]), FText::AsNumber(Message.Numbers[1]));
		}
		AddNotice(Text, ZoneNoticeSeconds);
	}
}

TSharedRef<SWidget> FCenizaHud::MakeObjectivePanel()
{
	return SNew(SBox).Visibility_Lambda([this]()
		{ return GetObjectiveText().IsEmpty() ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; })[Panel(SNew(STextBlock)
			.Text_Lambda([this]() { return GetObjectiveText(); })
			.Font(CenizaUi::Font(CenizaUi::SmallSize, false))
			.ColorAndOpacity(CenizaUi::TextColor)
			.WrapTextAt(ObjectiveWrapWidth))];
}

FText FCenizaHud::GetObjectiveText() const
{
	const UCenizaZoneSubsystem* Zone = GetZone();
	const UCenizaTextSubsystem* Texts = TextsOf(Controller);
	const FName Key = Zone ? Zone->GetObjectiveKey() : FName();
	if (!Texts || Key.IsNone())
	{
		return FText::GetEmpty();
	}
	// Some objectives name a key or button: the one the player has.
	return FText::Format(FText::FromString(TEXT("{0}: {1}")), Texts->Get(TEXT("Hud.Objective")), Texts->GetWithKeys(Key));
}

TSharedRef<SWidget> FCenizaHud::MakeAbilityPanel()
{
	const auto Row = [this](FName Ability, const TCHAR* NameKey, SCenizaAbilityDial::EShape Shape) -> TSharedRef<SWidget>
	{
		return SNew(SBox).Visibility_Lambda(
			[this, Ability]()
			{
				double Fraction = 0.0;
				double Seconds = 0.0;
				const UCenizaZoneSubsystem* Zone = GetZone();
				return Zone && Zone->GetAbilityState(Ability, Fraction, Seconds) ? EVisibility::SelfHitTestInvisible
																				 : EVisibility::Collapsed;
			})[Panel(SNew(SHorizontalBox) +
						 SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SCenizaAbilityDial)
								 .Shape(Shape)
								 .FractionLeft_Lambda(
									 [this, Ability]()
									 {
										 double Fraction = 0.0;
										 double Seconds = 0.0;
										 const UCenizaZoneSubsystem* Zone = GetZone();
										 return Zone && Zone->GetAbilityState(Ability, Fraction, Seconds) ? static_cast<float>(Fraction)
																										  : 0.0f;
									 })] +
						 SHorizontalBox::Slot()
							 .AutoWidth()
							 .VAlign(VAlign_Center)
							 .Padding(12.0f, 0.0f, 0.0f,
								 0.0f)[SNew(SVerticalBox) +
									   SVerticalBox::Slot().AutoHeight()[Label(TAttribute<FText>::CreateLambda(
																				   [this, NameKey]()
																				   {
																					   const UCenizaTextSubsystem* Texts =
																						   TextsOf(Controller);
																					   return Texts ? Texts->GetWithKeys(NameKey)
																									: FText::GetEmpty();
																				   }),
										   CenizaUi::BodySize, true)] +
									   SVerticalBox::Slot().AutoHeight()[Label(
										   TAttribute<FText>::CreateLambda([this, Ability]() { return GetAbilityWaitText(Ability); }))]],
			14.0f, 8.0f)];
	};
	return SNew(SVerticalBox) +
		   SVerticalBox::Slot().AutoHeight().Padding(
			   0.0f, 4.0f)[Row(AbilityIds::Pulse, TEXT("Hud.Pulse"), SCenizaAbilityDial::EShape::Circle)] +
		   SVerticalBox::Slot().AutoHeight().Padding(
			   0.0f, 4.0f)[Row(AbilityIds::Dash, TEXT("Hud.Dash"), SCenizaAbilityDial::EShape::Arrow)];
}

FText FCenizaHud::GetAbilityWaitText(FName Ability) const
{
	const UCenizaZoneSubsystem* Zone = GetZone();
	const UCenizaTextSubsystem* Texts = TextsOf(Controller);
	double Fraction = 0.0;
	double Seconds = 0.0;
	if (!Zone || !Texts || !Zone->GetAbilityState(Ability, Fraction, Seconds))
	{
		return FText::GetEmpty();
	}
	return Fraction <= 0.0 ? Texts->Get(TEXT("Hud.AbilityReady"))
						   : FText::Format(Texts->Get(TEXT("Hud.AbilityWait")), FText::AsNumber(FMath::CeilToInt(Seconds)));
}
