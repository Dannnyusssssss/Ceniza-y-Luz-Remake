#include "CenizaHud.h"

#include "CenizaPlayerController.h"
#include "CenizaTravelSubsystem.h"
#include "Engine/GameInstance.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"

/* What a journey between zones asks of the HUD. */

UCenizaTravelSubsystem* FCenizaHud::GetJourneys() const
{
	const UGameInstance* Instance = Controller.GetGameInstance();
	return Instance ? Instance->GetSubsystem<UCenizaTravelSubsystem>() : nullptr;
}

bool FCenizaHud::IsHeldByJourney() const
{
	const UCenizaTravelSubsystem* Journeys = GetJourneys();
	return Journeys && (Journeys->IsTravelling() || Journeys->IsBannerUp());
}

TSharedRef<SWidget> FCenizaHud::WrapForJourney(const TSharedRef<SWidget>& Content)
{
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
		.Padding(0.0f)
		.ColorAndOpacity_Lambda(
			[this]()
			{
				const UCenizaTravelSubsystem* Journeys = GetJourneys();
				return FLinearColor(1.0f, 1.0f, 1.0f, Journeys ? Journeys->GetHudAlpha() : 1.0f);
			})[Content];
}
