#include "CenizaTravelSubsystem.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaPlayerController.h"
#include "CenizaSessionSubsystem.h"
#include "CenizaTextSubsystem.h"
#include "CenizaZoneSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameMapsSettings.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

#include "../UI/Travel/SCenizaTravelLayer.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaLevel, Log, All);

using namespace Ceniza;

/*
 * The only place of the game that changes level (TravelContentTests.cpp fails if another one appears), and what happens when
 * the destination does not open: the saved place goes back to where the journey started and the player with it.
 */

namespace
{
	/** Frames the destination has to stay fit to be seen. */
	constexpr int32 FramesReady = 2;
	/** Seconds of running game (not of blocking load) before giving up. */
	constexpr double SecondsToAppear = 3.0;
	constexpr double SecondsToSettle = 10.0;
	constexpr double LongestCountedFrame = 0.1;
} // namespace

void UCenizaTravelSubsystem::LoadDestination()
{
	Load = ELoad::Loading;
	WaitSeconds = 0.0;
	ReadyFrames = 0;
	bLoadFailed = false;

	FString MapPath = Trip.MapPath;
	bool bCheck = true;
#if !UE_BUILD_SHIPPING
	if (DebugFailure != 0 && !bRecovering)
	{
		MapPath = TEXT("/Game/Maps/L_Nowhere");
		bCheck = DebugFailure != 2;
		DebugFailure = 0;
	}
#endif
	if (bCheck && !FPackageName::DoesPackageExist(MapPath))
	{
		UE_LOG(LogCenizaLevel, Warning, TEXT("There is no level %s."), *MapPath);
		bLoadFailed = true;
		return;
	}

	UGameInstance* Instance = GetGameInstance();
	if (UCenizaSessionSubsystem* Session = Instance->GetSubsystem<UCenizaSessionSubsystem>())
	{
		Session->SetEntry(Trip.Target == ETarget::Zone	  ? ECenizaEntry::Adventure
						  : Trip.Target == ETarget::Arena ? ECenizaEntry::Arena
														  : ECenizaEntry::StartScreen);
	}
	LoadAskedAt = FPlatformTime::Seconds();
#if !UE_BUILD_SHIPPING
	if (DebugDelay > 0.0)
	{
		// A slow disk: the game stands still with the card on screen.
		FPlatformProcess::Sleep(static_cast<float>(DebugDelay));
	}
#endif
	UE_LOG(LogCenizaLevel, Log, TEXT("Opening %s."), *MapPath);
	UGameplayStatics::OpenLevel(Instance, FName(*MapPath));
}

void UCenizaTravelSubsystem::OnMapLoaded(UWorld* World)
{
	if (Load != ELoad::Loading || !World || World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	LastLoadSeconds = FPlatformTime::Seconds() - LoadAskedAt;
	const FString Loaded = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	if (Loaded != Trip.MapPath)
	{
		UE_LOG(LogCenizaLevel, Warning, TEXT("%s opened instead of %s."), *Loaded, *Trip.MapPath);
		bLoadFailed = true;
		return;
	}
	Load = ELoad::Settling;
	WaitSeconds = 0.0;
	ReadyFrames = 0;
	// The character of the new level is another one.
	LockedHero.Reset();
}

void UCenizaTravelSubsystem::OnTravelFailed(UWorld* World, ETravelFailure::Type Type, const FString& Reason)
{
	if (Load != ELoad::Loading && Load != ELoad::Settling)
	{
		return;
	}
	UE_LOG(LogCenizaLevel, Warning, TEXT("The level change failed (%d): %s"), static_cast<int32>(Type), *Reason);
	// Handled on the next frame, out of the engine's own level change.
	bLoadFailed = true;
}

void UCenizaTravelSubsystem::CheckDestination(double Delta)
{
	const double Step = FMath::Min(Delta, LongestCountedFrame);
	if (bLoadFailed)
	{
		// The engine answers a level that fails with a travel of its own to the default map. That one goes first: run after
		// the way back, it would undo it.
		const FWorldContext* Context = GetGameInstance()->GetWorldContext();
		if (Context && !Context->TravelURL.IsEmpty() && WaitSeconds < SecondsToSettle)
		{
			WaitSeconds += Step;
			return;
		}
		bLoadFailed = false;
		Recover(TEXT("the level did not open"));
		return;
	}
	if (Load == ELoad::Loading)
	{
		WaitSeconds += Step;
		if (WaitSeconds > SecondsToAppear)
		{
			Recover(TEXT("the level never loaded"));
		}
		return;
	}
	if (Load != ELoad::Settling)
	{
		return;
	}
	WaitSeconds += Step;
	ReadyFrames = IsDestinationReady() ? ReadyFrames + 1 : 0;
	const bool bGiveUp = WaitSeconds > SecondsToSettle;
	if (ReadyFrames < FramesReady && !bGiveUp)
	{
		return;
	}
	if (bGiveUp)
	{
		const ACenizaPlayerController* Controller = GetController();
		const UWorld* World = Controller ? Controller->GetWorld() : nullptr;
		const UCenizaZoneSubsystem* Zone = World ? World->GetSubsystem<UCenizaZoneSubsystem>() : nullptr;
		if (Trip.Target == ETarget::Zone && !bRecovering && !(Zone && Zone->IsInZone()))
		{
			Recover(TEXT("the zone never started"));
			return;
		}
		// Better to show what there is than to leave the player behind the ink.
		UE_LOG(LogCenizaLevel, Warning, TEXT("%s is not ready after %.0f s: shown as it is."), *Trip.MapPath, SecondsToSettle);
	}
	Load = ELoad::None;
	Timeline.NotifyReady();
}

bool UCenizaTravelSubsystem::IsDestinationReady() const
{
	ACenizaPlayerController* Controller = GetController();
	if (!Controller || !Controller->HasActorBegunPlay())
	{
		return false;
	}
	if (Trip.Target == ETarget::Title)
	{
		return true;
	}
	UWorld* World = Controller->GetWorld();
	const ACenizaPlayerCharacter* Hero = GetHero();
	if (!Hero || !Hero->HasActorBegunPlay() || !Hero->GetCharacterMovement()->IsMovingOnGround())
	{
		return false;
	}
	if (Trip.Target == ETarget::Arena)
	{
		const UCenizaArenaSubsystem* Arena = World->GetSubsystem<UCenizaArenaSubsystem>();
		return Arena && Arena->IsRunning();
	}
	const UCenizaZoneSubsystem* Zone = World->GetSubsystem<UCenizaZoneSubsystem>();
	UCenizaAdventureSubsystem* Adventure = GetGameInstance()->GetSubsystem<UCenizaAdventureSubsystem>();
	return Zone && Zone->IsReady() && Adventure && Adventure->ZoneOfWorld(*World) == Trip.ToZone;
}

void UCenizaTravelSubsystem::Recover(const TCHAR* Why)
{
	UE_LOG(LogCenizaLevel, Warning, TEXT("Journey to %s given up: %s."), *Trip.MapPath, Why);
	Load = ELoad::None;
	WaitSeconds = 0.0;
	ReadyFrames = 0;
	const bool bSecond = bRecovering;
	if (!Timeline.Fail())
	{
		return;
	}
	ACenizaPlayerController* Controller = GetController();
	if (Trip.Target == ETarget::Title)
	{
		// Even the title did not open: stay where we are, with the game in the player's hands.
		Timeline.NotifyReady();
		if (Controller)
		{
			Controller->ResumeGame();
		}
		return;
	}
	bRecovering = true;

	const UCenizaTextSubsystem* Texts = GetGameInstance()->GetSubsystem<UCenizaTextSubsystem>();
	UCenizaAdventureSubsystem* Adventure = GetGameInstance()->GetSubsystem<UCenizaAdventureSubsystem>();
	const FText Destination =
		Trip.Target == ETarget::Arena && Texts ? Texts->Get(TEXT("Zone.Arena.The")) : ZonePhrase(Trip.ToZone, EPlaceForm::The);
	const bool bHasOrigin = !bSecond && Trip.Target == ETarget::Zone && !Trip.FromZone.IsNone() && !Trip.ReturnEntry.IsNone() &&
							Adventure && Adventure->IsActive();
	if (bHasOrigin)
	{
		const FPlace Back{Trip.FromZone, Trip.ReturnEntry};
		Adventure->GetProgress().Place = Back;
		if (!Adventure->SaveGame())
		{
			Adventure->SetPendingNotice(TEXT("World.AutosaveFailed"));
		}
		PendingNotice =
			Texts ? FText::Format(Texts->Get(TEXT("Travel.Failed")), Destination, ZonePhrase(Trip.FromZone, EPlaceForm::To)) : FText();
		Trip.ToZone = Trip.FromZone;
		Trip.MapPath = UCenizaAdventureSubsystem::MapPathForZone(Trip.FromZone);

		UWorld* World = Controller ? Controller->GetWorld() : nullptr;
		UCenizaZoneSubsystem* Zone = World ? World->GetSubsystem<UCenizaZoneSubsystem>() : nullptr;
		if (Zone && Zone->IsReady() && Adventure->ZoneOfWorld(*World) == Trip.FromZone)
		{
			// The level of the origin is still the one loaded: nothing has to be opened.
			Zone->ReturnHero(Back);
			Load = ELoad::Settling;
		}
		else
		{
			Load = ELoad::Pending;
			FramesToLoad = FramesBeforeLoad;
		}
	}
	else
	{
		PendingNotice = Texts ? FText::Format(Texts->Get(TEXT("Travel.FailedMenu")), Destination) : FText();
		Trip = FTrip();
		Trip.Target = ETarget::Title;
		Trip.MapPath = FPackageName::ObjectPathToPackageName(UGameMapsSettings::GetGameDefaultMap());
		Load = ELoad::Pending;
		FramesToLoad = FramesBeforeLoad;
	}
	if (Layer.IsValid())
	{
		Layer->SetFailureMessage(PendingNotice);
	}
}
