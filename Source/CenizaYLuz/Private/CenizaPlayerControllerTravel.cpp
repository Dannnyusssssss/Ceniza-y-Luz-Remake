#include "CenizaPlayerController.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaSessionSubsystem.h"
#include "CenizaTravelSubsystem.h"
#include "CenizaZoneSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UI/CenizaScreenHost.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaLeave, Log, All);

using namespace Ceniza;

/*
 * What the menus and the death screen ask for that takes the game somewhere else. The change of level itself belongs to
 * UCenizaTravelSubsystem.
 */

UCenizaTravelSubsystem* ACenizaPlayerController::GetJourneys() const
{
	const UGameInstance* Instance = GetGameInstance();
	return Instance ? Instance->GetSubsystem<UCenizaTravelSubsystem>() : nullptr;
}

bool ACenizaPlayerController::IsTravelling() const
{
	const UCenizaTravelSubsystem* Journeys = GetJourneys();
	return Journeys && Journeys->IsTravelling();
}

void ACenizaPlayerController::StartNewAdventure(FName CharacterId)
{
	UGameInstance* Instance = GetGameInstance();
	UCenizaSessionSubsystem* Session = Instance ? Instance->GetSubsystem<UCenizaSessionSubsystem>() : nullptr;
	UCenizaAdventureSubsystem* Adventure = Instance ? Instance->GetSubsystem<UCenizaAdventureSubsystem>() : nullptr;
	// Asked twice, the saved game is not written over twice.
	if (!IsTravelling() && Session && Adventure && Session->SetCharacterId(CharacterId) &&
		Adventure->StartNewGame(Session->GetCharacterId()))
	{
		if (UCenizaTravelSubsystem* Journeys = GetJourneys())
		{
			Journeys->EnterAdventure(Adventure->GetProgress().Place.Zone);
		}
	}
}

bool ACenizaPlayerController::ContinueAdventure()
{
	if (IsTravelling())
	{
		return true;
	}
	UGameInstance* Instance = GetGameInstance();
	UCenizaAdventureSubsystem* Adventure = Instance ? Instance->GetSubsystem<UCenizaAdventureSubsystem>() : nullptr;
	UCenizaTravelSubsystem* Journeys = GetJourneys();
	if (!Adventure || !Journeys || !Adventure->ContinueGame())
	{
		return false;
	}
	return Journeys->EnterAdventure(Adventure->GetProgress().Place.Zone);
}

void ACenizaPlayerController::RetryAfterDeath()
{
	if (IsTravelling())
	{
		return;
	}
	if (Screens.IsValid())
	{
		Screens->HideDeath();
	}
	UCenizaZoneSubsystem* Zone = GetWorld()->GetSubsystem<UCenizaZoneSubsystem>();
	if (Zone && Zone->IsInZone())
	{
		// The zone puts the character back at its last safe place (the level may change).
		Zone->RespawnHero();
		return;
	}
	if (ACenizaPlayerCharacter* Hero = Cast<ACenizaPlayerCharacter>(GetPawn()))
	{
		Hero->Revive();
	}
	if (UCenizaArenaSubsystem* Arena = GetWorld()->GetSubsystem<UCenizaArenaSubsystem>())
	{
		Arena->RetryWave();
	}
}

void ACenizaPlayerController::StartArenaSession(FName CharacterId)
{
	UGameInstance* Instance = GetGameInstance();
	UCenizaSessionSubsystem* Session = Instance ? Instance->GetSubsystem<UCenizaSessionSubsystem>() : nullptr;
	UCenizaTravelSubsystem* Journeys = GetJourneys();
	if (!Session || !Journeys || IsTravelling())
	{
		return;
	}
	Session->SetCharacterId(CharacterId);
	UE_LOG(LogCenizaLeave, Log, TEXT("Opening the practice arena with %s."), *CharacterId.ToString());
	Journeys->OpenArena();
}

void ACenizaPlayerController::ReturnToStart()
{
	// Leaving a game opens the start level clean, at the start screen. What was not saved at a beacon or on arriving at a
	// zone is left behind. The game stays paused behind the ink.
	if (UCenizaTravelSubsystem* Journeys = GetJourneys())
	{
		UE_LOG(LogCenizaLeave, Log, TEXT("Back to the start screen."));
		Journeys->OpenTitle();
	}
}

void ACenizaPlayerController::OnTravelEnded()
{
	// A key held on the way would never be released for the game, or would act the moment it is given back.
	FlushPressedKeys();
	if (ACenizaPlayerCharacter* Hero = Cast<ACenizaPlayerCharacter>(GetPawn()))
	{
		Hero->ClearHeldInput();
	}
	if (bGamepadLostOnTravel)
	{
		bGamepadLostOnTravel = false;
		PauseForLostGamepad(true);
	}
}

void ACenizaPlayerController::PauseForLostFocus()
{
	// Only where losing the focus pauses at all, and with a game running behind.
	if (ActivationHandle.IsValid() && IsGameplayActive())
	{
		OnApplicationActivationChanged(false);
	}
}
