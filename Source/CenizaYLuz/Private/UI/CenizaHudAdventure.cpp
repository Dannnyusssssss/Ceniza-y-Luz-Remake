#include "CenizaHud.h"

#include "CenizaPlayerCharacter.h"
#include "CenizaPlayerController.h"
#include "CenizaTextSubsystem.h"
#include "CenizaTravelSubsystem.h"
#include "CenizaWorld.h"

using namespace Ceniza;

/* What a zone puts on the HUD: the Sparks, what the interaction would do, the messages, what to do next and the abilities. */

namespace
{
	/** How long a message of the zone stays, in seconds. */
	constexpr double ZoneNoticeSeconds = 6.0;
} // namespace

void FCenizaHud::RefreshZone()
{
	const UCenizaZoneSubsystem* Zone = GetZone();
	const UCenizaTextSubsystem* Texts = GetTexts();
	const bool bReady = Zone && Zone->IsReady() && Texts;

	const int32 Sparks = bReady ? Zone->GetSparks() : INDEX_NONE;
	if (Sparks != ShownSparks)
	{
		ShownSparks = Sparks;
		SparksText = bReady ? Texts->Number(Sparks) : FText::GetEmpty();
		SparksLabel =
			bReady ? FText::Format(FText::FromString(TEXT("{0}: {1}")), Texts->Get(TEXT("Hud.Sparks")), SparksText) : FText::GetEmpty();
	}

	const FName Objective = bReady ? Zone->GetObjectiveKey() : FName();
	if (Objective != ShownObjective || bKeysStale)
	{
		RefreshObjective(Objective);
	}

	ACenizaPlayerCharacter const* Hero = GetHero();
	FVector Spot = FVector::ZeroVector;
	FName Held;
	if (!Hero || !Hero->GetLockedSpot(Spot, Held) || !Texts)
	{
		Held = FName();
	}
	if (Held != ShownLock)
	{
		ShownLock = Held;
		LockName = Held.IsNone() ? FText::GetEmpty() : FText::Format(Texts->Get(TEXT("Hud.LockOn")), Texts->Get(Held));
	}

	RefreshPrompt();
	RefreshAbilities();
}

void FCenizaHud::RefreshObjective(FName Key)
{
	ShownObjective = Key;
	const UCenizaTextSubsystem* Texts = GetTexts();
	if (!Texts || Key.IsNone())
	{
		ObjectiveText = FText::GetEmpty();
		return;
	}
	// The short line of the objective where there is one; the pause menu has it whole.
	const FName Short(*(Key.ToString() + TEXT(".Short")));
	ObjectiveText = Texts->GetWithKeys(Texts->Has(Short) ? Short : Key);
}

void FCenizaHud::RefreshPrompt()
{
	const UCenizaZoneSubsystem* Zone = GetZone();
	const UCenizaTextSubsystem* Texts = GetTexts();
	const FCenizaZonePrompt Prompt = Zone && Zone->IsReady() ? Zone->GetPrompt() : FCenizaZonePrompt();
	if (Prompt == ShownPrompt && !bKeysStale)
	{
		return;
	}
	ShownPrompt = Prompt;
	if (!Texts || Prompt.Key.IsNone())
	{
		PromptText = FText::GetEmpty();
		PromptLabel = FText::GetEmpty();
		return;
	}
	PromptText = Texts->Get(Prompt.Key);
	if (!Prompt.ArgKey.IsNone())
	{
		PromptText = FText::Format(PromptText, Texts->Get(Prompt.ArgKey));
	}
	// Where an exit leads is only said: there is no key to press.
	PromptLabel =
		Prompt.bPlain ? PromptText : FText::Format(Texts->Get(TEXT("Prompt.Press")), Texts->GetWithKeys(TEXT("Prompt.Key")), PromptText);
}

void FCenizaHud::RefreshAbilities()
{
	const UCenizaZoneSubsystem* Zone = GetZone();
	const UCenizaTextSubsystem* Texts = GetTexts();
	for (FAbilityLine& Ability : Abilities)
	{
		double Fraction = 0.0;
		double Seconds = 0.0;
		Ability.bShown = Zone && Texts && Zone->GetAbilityState(Ability.Id, Fraction, Seconds);
		if (!Ability.bShown)
		{
			continue;
		}
		Ability.Fraction = static_cast<float>(Fraction);
		const int32 Left = Fraction <= 0.0 ? 0 : FMath::Max(FMath::CeilToInt(Seconds), 1);
		if (Left != Ability.Seconds)
		{
			Ability.Seconds = Left;
			Ability.Wait =
				Left == 0 ? Texts->Get(TEXT("Hud.AbilityReady")) : FText::Format(Texts->Get(TEXT("Hud.AbilityWait")), Texts->Number(Left));
		}
	}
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
	const UCenizaTextSubsystem* Texts = GetTexts();
	FZoneMessage Message;
	while (Zone && Texts && Zone->PopMessage(Message))
	{
		FText Text = Texts->GetWithKeys(Message.Key);
		if (!Message.Name.IsNone())
		{
			Text = FText::Format(Text, Texts->Get(Message.Name));
		}
		else if (Message.Numbers.Num() == 1)
		{
			Text = FText::Format(Text, Texts->Number(Message.Numbers[0]));
		}
		else if (Message.Numbers.Num() > 1)
		{
			Text = FText::Format(Text, Texts->Number(Message.Numbers[0]), Texts->Number(Message.Numbers[1]));
		}
		AddNotice(Text, ZoneNoticeSeconds);
	}
}
