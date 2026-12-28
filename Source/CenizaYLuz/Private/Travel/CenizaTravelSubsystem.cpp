#include "CenizaTravelSubsystem.h"

#include "../UI/Travel/SCenizaTravelLayer.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaEnemyAssets.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaPlayerController.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTextSubsystem.h"
#include "CenizaTravelRules.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameMapsSettings.h"
#include "HAL/PlatformTime.h"
#include "Misc/PackageName.h"
#include "UObject/UObjectGlobals.h"

#include "CenizaTravelInput.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaJourney, Log, All);

using namespace Ceniza;

void UCenizaTravelSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	MapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UCenizaTravelSubsystem::OnMapLoaded);
	if (GEngine)
	{
		FailureHandle = GEngine->OnTravelFailure().AddUObject(this, &UCenizaTravelSubsystem::OnTravelFailed);
	}
}

void UCenizaTravelSubsystem::Deinitialize()
{
	Timeline.Reset();
	StopTicking();
	ReleaseInput();
	RemoveLayer();
	RemoveBanner();
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapHandle);
	if (GEngine)
	{
		GEngine->OnTravelFailure().Remove(FailureHandle);
	}
	Super::Deinitialize();
}

bool UCenizaTravelSubsystem::HoldsWorld(const UWorld* World)
{
	const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
	const UCenizaTravelSubsystem* Journeys = Instance ? Instance->GetSubsystem<UCenizaTravelSubsystem>() : nullptr;
	return Journeys && Journeys->IsTravelling();
}

bool UCenizaTravelSubsystem::LeaveByExit(const FExitDef& Exit)
{
	FTrip Next;
	Next.Target = ETarget::Zone;
	Next.FromZone = Exit.Zone;
	Next.ToZone = Exit.ToZone;
	Next.MapPath = UCenizaAdventureSubsystem::MapPathForZone(Exit.ToZone);
	UCenizaAdventureSubsystem* Adventure = GetGameInstance()->GetSubsystem<UCenizaAdventureSubsystem>();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	if (Catalog)
	{
		if (const FZoneDef* Zone = Catalog->FindZone(Exit.Zone))
		{
			Next.Heading = ExitHeading(Zone->Bounds, Exit.Area);
		}
		const ACenizaPlayerCharacter* Hero = GetHero();
		const FVector2D From =
			Exit.Area.bIsValid ? Exit.Area.GetCenter() : (Hero ? FVector2D(Hero->GetActorLocation()) : FVector2D::ZeroVector);
		FPlace Back;
		if (NearestArrival(*Catalog, Exit.Zone, From, Back))
		{
			Next.ReturnEntry = Back.Entry;
		}
	}
	return Begin(ETravelKind::Exit, Next);
}

bool UCenizaTravelSubsystem::Respawn(FName FromZone, FName ToZone)
{
	FTrip Next;
	Next.FromZone = FromZone;
	Next.ToZone = ToZone;
	Next.MapPath = UCenizaAdventureSubsystem::MapPathForZone(ToZone);
	UCenizaAdventureSubsystem* Adventure = GetGameInstance()->GetSubsystem<UCenizaAdventureSubsystem>();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	const ACenizaPlayerCharacter* Hero = GetHero();
	FPlace Back;
	if (Catalog && Hero && NearestArrival(*Catalog, FromZone, FVector2D(Hero->GetActorLocation()), Back))
	{
		Next.ReturnEntry = Back.Entry;
	}
	return Begin(ETravelKind::Respawn, Next);
}

bool UCenizaTravelSubsystem::EnterAdventure(FName ToZone)
{
	FTrip Next;
	Next.ToZone = ToZone;
	Next.MapPath = UCenizaAdventureSubsystem::MapPathForZone(ToZone);
	return Begin(ETravelKind::Resume, Next);
}

bool UCenizaTravelSubsystem::OpenArena()
{
	FTrip Next;
	Next.Target = ETarget::Arena;
	Next.MapPath = CenizaEnemyAssets::ArenaMapPath;
	return Begin(ETravelKind::Practice, Next);
}

bool UCenizaTravelSubsystem::OpenTitle()
{
	FTrip Next;
	Next.Target = ETarget::Title;
	Next.MapPath = FPackageName::ObjectPathToPackageName(UGameMapsSettings::GetGameDefaultMap());
	return Begin(ETravelKind::Title, Next);
}

bool UCenizaTravelSubsystem::Begin(ETravelKind Kind, const FTrip& NewTrip)
{
	const UCenizaSettingsSubsystem* Settings = GetGameInstance()->GetSubsystem<UCenizaSettingsSubsystem>();
	FTravelOptions Options;
	Options.Kind = Kind;
	Options.bReduceMotion = Settings && Settings->IsReduceMotion();
	Options.bReduceFlashing = Settings && Settings->IsReduceFlashing();
	const double Now = FPlatformTime::Seconds();
	if (!Timeline.Start(Options, Now))
	{
		UE_LOG(LogCenizaJourney, Log, TEXT("A journey is under way: the new one is ignored."));
		return false;
	}
	Trip = NewTrip;
	Load = ELoad::None;
	Walk = EWalk::None;
	FramesToLoad = 0;
	LastTick = Now;
	bLoadFailed = false;
	bRecovering = false;
	bFocusLost = false;
	bControlHeld = true;
	LockedHero.Reset();
	PendingNotice = FText::GetEmpty();
	UE_LOG(LogCenizaJourney, Log, TEXT("Journey %d: %s -> %s."), static_cast<int32>(Kind), *Trip.FromZone.ToString(), *Trip.MapPath);

	RemoveBanner();
	ShowLayer(MakeCard(Kind, Trip));
	TakeInput();
	if (!TickHandle.IsValid())
	{
		TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UCenizaTravelSubsystem::Tick));
	}
	// The character is held from this very moment: nothing can reach it on the way.
	DriveCharacter();
	return true;
}

bool UCenizaTravelSubsystem::Tick(float DeltaTime)
{
	const double Now = FPlatformTime::Seconds();
	const double Delta = FMath::Max(Now - LastTick, 0.0);
	LastTick = Now;

	const ETravelPhase Before = Timeline.GetPhase();
	const FTravelSignals Signals = Timeline.Advance(Now);
	if (Timeline.GetPhase() != Before)
	{
		UE_LOG(LogCenizaJourney, Log, TEXT("Phase %d at %.2f s."), static_cast<int32>(Timeline.GetPhase()), Timeline.GetElapsed(Now));
	}
	if (Signals.bLoadDue)
	{
		Load = ELoad::Pending;
		FramesToLoad = FramesBeforeLoad;
	}
	if (Load == ELoad::Pending && --FramesToLoad <= 0)
	{
		LoadDestination();
	}
	CheckDestination(Delta);
	DriveCharacter();
	if (Signals.bControlReturned)
	{
		OnControlReturned();
	}
	WatchBanner();

	if (Timeline.GetPhase() == ETravelPhase::Idle)
	{
		RemoveBanner();
		RemoveLayer();
		TickHandle.Reset();
		return false;
	}
	return true;
}

void UCenizaTravelSubsystem::DriveCharacter()
{
	ACenizaPlayerCharacter* Hero = GetHero();
	if (!Hero || !Hero->HasActorBegunPlay() || !Timeline.IsControlLocked())
	{
		return;
	}
	if (LockedHero.Get() != Hero)
	{
		LockedHero = Hero;
		Walk = EWalk::None;
		Hero->BeginTravelLock();
	}
	if (Timeline.WalksOut() && Walk == EWalk::None)
	{
		Walk = EWalk::Out;
		const FVector Forward = Hero->GetActorForwardVector();
		Hero->ScriptWalk(Trip.Heading.IsZero() ? FVector2D(Forward) : Trip.Heading, Timeline.GetWalkOutSeconds());
	}
	else if (Timeline.WalksIn() && Walk != EWalk::In && Load == ELoad::None)
	{
		// Arrived: the arrival point faces into the zone.
		Walk = EWalk::In;
		Hero->ScriptWalk(FVector2D(Hero->GetActorForwardVector()), Timeline.GetWalkInSeconds());
	}
}

void UCenizaTravelSubsystem::OnControlReturned()
{
	const double Now = FPlatformTime::Seconds();
	LastControlSeconds = Timeline.GetElapsed(Now);
	bControlHeld = false;
	UE_LOG(LogCenizaJourney, Log, TEXT("Control back after %.2f s (level change %.2f s)."), LastControlSeconds, LastLoadSeconds);
	ReleaseInput();
	RemoveLayer();
	ACenizaPlayerController* Controller = GetController();
	if (Controller)
	{
		// What was held or pressed on the way stays there.
		Controller->OnTravelEnded();
		if (bFocusLost)
		{
			Controller->PauseForLostFocus();
		}
	}
	bFocusLost = false;
}

void UCenizaTravelSubsystem::TakeInput()
{
	ReleaseInput();
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}
	if (!Device.IsValid())
	{
		Device = MakeShared<FCenizaUiDevice>();
	}
	Input = MakeShared<FCenizaTravelInput>(Device.ToSharedRef());
	Input->OnConfirm = [this]() { Timeline.Skip(); };
	// Before the menus' reader: theirs must not act either.
	FSlateApplication::Get().RegisterInputPreProcessor(Input, 0);
	ActivationHandle =
		FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(this, &UCenizaTravelSubsystem::OnActivationChanged);
}

void UCenizaTravelSubsystem::ReleaseInput()
{
	if (FSlateApplication::IsInitialized())
	{
		if (Input.IsValid())
		{
			FSlateApplication::Get().UnregisterInputPreProcessor(Input);
		}
		FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(ActivationHandle);
	}
	ActivationHandle.Reset();
	Input.Reset();
}

void UCenizaTravelSubsystem::OnActivationChanged(bool bActive)
{
	// The pause waits for the end of the journey (the controller applies its own rules then).
	bFocusLost |= !bActive;
}

void UCenizaTravelSubsystem::StopTicking()
{
	if (TickHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
		TickHandle.Reset();
	}
}

bool UCenizaTravelSubsystem::TakeNotice(FText& Out)
{
	if (PendingNotice.IsEmpty() || Timeline.IsControlLocked())
	{
		return false;
	}
	Out = PendingNotice;
	PendingNotice = FText::GetEmpty();
	return true;
}

ACenizaPlayerController* UCenizaTravelSubsystem::GetController() const
{
	const UWorld* World = GetGameInstance()->GetWorld();
	return World ? Cast<ACenizaPlayerController>(World->GetFirstPlayerController()) : nullptr;
}

ACenizaPlayerCharacter* UCenizaTravelSubsystem::GetHero() const
{
	const ACenizaPlayerController* Controller = GetController();
	return Controller ? Cast<ACenizaPlayerCharacter>(Controller->GetPawn()) : nullptr;
}
