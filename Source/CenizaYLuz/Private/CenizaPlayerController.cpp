#include "CenizaPlayerController.h"

#include "Camera/CameraActor.h"
#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaCharacterAssets.h"
#include "CenizaDisplaySettings.h"
#include "CenizaEnemyAssets.h"
#include "CenizaGameMode.h"
#include "CenizaInputSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "UI/CenizaHud.h"
#include "UI/CenizaScreenHost.h"
#include "CenizaSessionSubsystem.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaZoneSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "Framework/Application/SlateApplication.h"
#include "GameMapsSettings.h"
#include "InputAction.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

#if !UE_BUILD_SHIPPING
#include "UI/CenizaDebugOverlay.h"
#include "Containers/Ticker.h"
#include "HAL/PlatformTime.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogCenizaPause, Log, All);

using namespace Ceniza;

ACenizaPlayerController::ACenizaPlayerController()
{
	// The map has a fixed look-test camera that would take the view when the player spawns: the character's own camera rules.
	bAutoManageActiveCameraTarget = false;
}

ACenizaPlayerController::~ACenizaPlayerController() = default;

void ACenizaPlayerController::BeginPlay()
{
	Super::BeginPlay();

	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);

	if (const ULocalPlayer* Local = GetLocalPlayer())
	{
		if (UCenizaInputSubsystem* Actions = Local->GetSubsystem<UCenizaInputSubsystem>())
		{
			Actions->InstallContext();
		}
	}

	// Only the real game pauses when the window loses the focus (not the editor's play-in-editor session).
	bool bPauseOnFocusLoss = IsRunningGame();
#if !UE_BUILD_SHIPPING
	// Development: an unattended walkthrough keeps running behind other windows.
	bPauseOnFocusLoss &= !FParse::Param(FCommandLine::Get(), TEXT("NoFocusPause"));
#endif
	if (bPauseOnFocusLoss && FSlateApplication::IsInitialized())
	{
		ActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(
			this, &ACenizaPlayerController::OnApplicationActivationChanged);
	}

	// The screens need a window; without one (tests, servers) the game runs with no menus.
	if (IsLocalController() && FSlateApplication::IsInitialized() && !IsRunningCommandlet())
	{
		Screens = MakeShared<FCenizaScreenHost>(*this);
		if (Screens->Install())
		{
			UGameInstance* Instance = GetGameInstance();
			const UCenizaSettingsSubsystem* Settings = Instance ? Instance->GetSubsystem<UCenizaSettingsSubsystem>() : nullptr;
			if (Settings)
			{
				CenizaDisplay::ApplyAtStart(Settings->GetSettings());
			}
			UCenizaSessionSubsystem* Session = Instance ? Instance->GetSubsystem<UCenizaSessionSubsystem>() : nullptr;
			// A development shortcut (-Character=Alba) and the arena entry of the menu go straight into the game; coming back from
			// the arena the notice was already read, so the start screen comes first.
			const ECenizaEntry Entry = Session ? Session->GetEntry() : ECenizaEntry::Menus;
			if (Session)
			{
				Session->SetEntry(ECenizaEntry::Menus);
			}
			if (Entry == ECenizaEntry::StartScreen)
			{
				Screens->BeginAtStart();
			}
			else
			{
				Screens->Begin(
					(Session && Session->WasCharacterForced()) || Entry == ECenizaEntry::Arena || Entry == ECenizaEntry::Adventure);
			}
			Hud = MakeShared<FCenizaHud>(*this);
			if (!Hud->Install())
			{
				Hud.Reset();
			}
		}
		else
		{
			Screens.Reset();
		}
	}
}

void ACenizaPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ActivationHandle.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(ActivationHandle);
	}
	ActivationHandle.Reset();

#if !UE_BUILD_SHIPPING
	DebugOverlay.Reset();
#endif
	Hud.Reset();
	if (Screens.IsValid())
	{
		Screens->Remove();
		Screens.Reset();
	}

	if (const ULocalPlayer* Local = GetLocalPlayer())
	{
		if (UCenizaInputSubsystem* Actions = Local->GetSubsystem<UCenizaInputSubsystem>())
		{
			Actions->RemoveContext();
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ACenizaPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	WatchHero(InPawn);
	// Automatic camera selection is off, so the view goes to the pawn explicitly (a cut, no blend).
	SetViewTarget(InPawn);
}

void ACenizaPlayerController::SetViewTarget(AActor* NewViewTarget, FViewTargetTransitionParams TransitionParams)
{
	// The map's own camera actors (look-test cameras) are switched on for player 0 by the engine; they must not take the view
	// from the character's camera unless the game asks for it (a cutscene will).
	if (!bAllowCameraActorTargets && GetPawn() && Cast<ACameraActor>(NewViewTarget))
	{
		return;
	}
	Super::SetViewTarget(NewViewTarget, TransitionParams);
}

void ACenizaPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	const ULocalPlayer* Local = GetLocalPlayer();
	UCenizaInputSubsystem* Actions = Local ? Local->GetSubsystem<UCenizaInputSubsystem>() : nullptr;
	if (Input && Actions)
	{
		if (const UInputAction* Pause = Actions->GetButtonAction(EGameAction::Pause))
		{
			Input->BindAction(Pause, ETriggerEvent::Started, this, &ACenizaPlayerController::OnPauseKey);
		}
		if (const UInputAction* Interact = Actions->GetButtonAction(EGameAction::Interact))
		{
			Input->BindAction(Interact, ETriggerEvent::Started, this, &ACenizaPlayerController::OnInteractKey);
		}
		if (const UInputAction* Inventory = Actions->GetButtonAction(EGameAction::Inventory))
		{
			Input->BindAction(Inventory, ETriggerEvent::Started, this, &ACenizaPlayerController::OnInventoryKey);
		}
	}
#if !UE_BUILD_SHIPPING
	// Development: F3 shows or hides the debug panel (it is not a game action and does not exist in Shipping builds).
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::F3, IE_Pressed, this, &ACenizaPlayerController::ToggleDebugOverlay);
	}
#endif
}

bool ACenizaPlayerController::IsGameplayActive() const
{
	return !Screens.IsValid() || Screens->IsPlaying();
}

void ACenizaPlayerController::OnPauseKey()
{
	// Only in the game: the menus handle their own keys, and a pause with nobody playing means nothing.
	if (!IsGameplayActive() && !PauseState.IsPaused())
	{
		return;
	}
	PauseState.Toggle();
	ApplyPauseState();
}

void ACenizaPlayerController::ResumeGame()
{
	PauseState.Resume();
	ApplyPauseState();
}

void ACenizaPlayerController::OnApplicationActivationChanged(bool bIsActive)
{
	if (bIsActive)
	{
		// Getting the focus back never resumes: the player decides. The menu takes the focus again.
		PauseState.OnFocusRegained();
		if (Screens.IsValid())
		{
			Screens->RefocusMenu();
		}
		return;
	}
	if (!IsGameplayActive())
	{
		// A menu has no game running behind it: nothing to pause.
		return;
	}
	PauseState.OnFocusLost();
	UE_LOG(LogCenizaPause, Log, TEXT("The window lost the focus: game paused."));
	ApplyPauseState();
}

void ACenizaPlayerController::ApplyPauseState()
{
	const bool bPaused = PauseState.IsPaused();
	if (bPaused)
	{
		if (ACenizaPlayerCharacter* Hero = Cast<ACenizaPlayerCharacter>(GetPawn()))
		{
			Hero->ClearHeldInput();
		}
	}
	// A screen of the adventure under the pause menu keeps the game waiting after it.
	SetPause(bPaused || (Screens.IsValid() && Screens->IsPanelOpen()));
	if (Screens.IsValid())
	{
		if (bPaused)
		{
			Screens->ShowPause(PauseState.WasPausedByFocusLoss());
		}
		else
		{
			Screens->HidePause();
		}
	}
	else
	{
		SetShowMouseCursor(bPaused);
	}
}

void ACenizaPlayerController::OnInteractKey()
{
	UCenizaZoneSubsystem* Zone = GetWorld()->GetSubsystem<UCenizaZoneSubsystem>();
	if (!IsGameplayActive() || !Zone)
	{
		return;
	}
	FCenizaZonePanelRequest Request;
	if (Zone->Interact(Request) && Screens.IsValid())
	{
		Screens->OpenPanel(Request);
	}
}

void ACenizaPlayerController::OnInventoryKey()
{
	const ACenizaPlayerCharacter* Hero = Cast<ACenizaPlayerCharacter>(GetPawn());
	if (Screens.IsValid() && IsGameplayActive() && Hero && !Hero->IsDefeated())
	{
		Screens->OpenInventory();
	}
}

void ACenizaPlayerController::OnPanelChanged()
{
	const bool bOpen = Screens.IsValid() && Screens->IsPanelOpen();
	if (bOpen)
	{
		if (ACenizaPlayerCharacter* Hero = Cast<ACenizaPlayerCharacter>(GetPawn()))
		{
			Hero->ClearHeldInput();
		}
		// A key held as the screen opens would never be released for the game.
		FlushPressedKeys();
	}
	SetPause(PauseState.IsPaused() || bOpen);
}

void ACenizaPlayerController::PauseFromPanel()
{
	PauseState.Toggle();
	ApplyPauseState();
}

void ACenizaPlayerController::OpenZone(FName Zone)
{
	UGameInstance* Instance = GetGameInstance();
	if (UCenizaSessionSubsystem* Session = Instance ? Instance->GetSubsystem<UCenizaSessionSubsystem>() : nullptr)
	{
		Session->SetEntry(ECenizaEntry::Adventure);
	}
	UGameplayStatics::OpenLevel(this, FName(*UCenizaAdventureSubsystem::MapPathForZone(Zone)));
}

void ACenizaPlayerController::StartNewAdventure(FName CharacterId)
{
	UGameInstance* Instance = GetGameInstance();
	UCenizaSessionSubsystem* Session = Instance ? Instance->GetSubsystem<UCenizaSessionSubsystem>() : nullptr;
	UCenizaAdventureSubsystem* Adventure = Instance ? Instance->GetSubsystem<UCenizaAdventureSubsystem>() : nullptr;
	if (Session && Adventure && Session->SetCharacterId(CharacterId) && Adventure->StartNewGame(Session->GetCharacterId()))
	{
		OpenZone(Adventure->GetProgress().Place.Zone);
	}
}

bool ACenizaPlayerController::ContinueAdventure()
{
	UGameInstance* Instance = GetGameInstance();
	UCenizaAdventureSubsystem* Adventure = Instance ? Instance->GetSubsystem<UCenizaAdventureSubsystem>() : nullptr;
	if (!Adventure || !Adventure->ContinueGame())
	{
		return false;
	}
	OpenZone(Adventure->GetProgress().Place.Zone);
	return true;
}

void ACenizaPlayerController::WatchHero(APawn* InPawn)
{
	if (ACenizaPlayerCharacter* Hero = Cast<ACenizaPlayerCharacter>(InPawn))
	{
		Hero->OnDeathScreenDue.RemoveAll(this);
		Hero->OnDeathScreenDue.AddUObject(this, &ACenizaPlayerController::ShowDeathScreen);
	}
}

void ACenizaPlayerController::ShowDeathScreen()
{
	if (Screens.IsValid() && IsGameplayActive())
	{
		if (ACenizaPlayerCharacter* Hero = Cast<ACenizaPlayerCharacter>(GetPawn()))
		{
			Hero->ClearHeldInput();
		}
		Screens->ShowDeath();
	}
}

void ACenizaPlayerController::RetryAfterDeath()
{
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
	if (UCenizaSessionSubsystem* Session = Instance ? Instance->GetSubsystem<UCenizaSessionSubsystem>() : nullptr)
	{
		Session->SetCharacterId(CharacterId);
		Session->SetEntry(ECenizaEntry::Arena);
	}
	UE_LOG(LogCenizaPause, Log, TEXT("Opening the practice arena with %s."), *CharacterId.ToString());
	UGameplayStatics::OpenLevel(this, FName(CenizaEnemyAssets::ArenaMapPath));
}

void ACenizaPlayerController::ReturnToStart()
{
	PauseState.Resume();
	SetPause(false);
	// Leaving a game opens the start level clean, at the start screen. What was not saved at a beacon or on arriving at a
	// zone is left behind.
	UGameInstance* Instance = GetGameInstance();
	if (UCenizaSessionSubsystem* Session = Instance ? Instance->GetSubsystem<UCenizaSessionSubsystem>() : nullptr)
	{
		Session->SetEntry(ECenizaEntry::StartScreen);
	}
	UE_LOG(LogCenizaPause, Log, TEXT("Back to the start screen."));
	UGameplayStatics::OpenLevel(this, FName(*UGameMapsSettings::GetGameDefaultMap()));
}

void ACenizaPlayerController::QuitGame()
{
	UKismetSystemLibrary::QuitGame(GetWorld(), this, EQuitPreference::Quit, false);
}

FName ACenizaPlayerController::GetChosenCharacter() const
{
	if (const UGameInstance* Instance = GetGameInstance())
	{
		if (const UCenizaSessionSubsystem* Session = Instance->GetSubsystem<UCenizaSessionSubsystem>())
		{
			return Session->GetCharacterId();
		}
	}
	return FName(CenizaCharacterAssets::DefaultCharacterId);
}

#if !UE_BUILD_SHIPPING
void ACenizaPlayerController::ToggleDebugOverlay()
{
	if (!DebugOverlay.IsValid())
	{
		DebugOverlay = MakeShared<FCenizaDebugOverlay>(*this);
	}
	DebugOverlay->Toggle();
}

void ACenizaPlayerController::DebugPressKey(const FKey& Key)
{
	constexpr float HoldSeconds = 0.1f;
	if (Screens.IsValid() && Screens->IsMenuUp())
	{
		// A menu is up: the key goes through Slate, like a real key press.
		FSlateApplication& Slate = FSlateApplication::Get();
		Slate.ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
												 [Key](float)
												 {
													 if (FSlateApplication::IsInitialized())
													 {
														 FSlateApplication::Get().ProcessKeyUpEvent(
															 FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
													 }
													 return false;
												 }),
			HoldSeconds);
		return;
	}
	// In the game: straight into the player input.
	FViewport* const Viewport = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
	InputKey(
		FInputKeyEventArgs(Viewport, FInputDeviceId::CreateFromInternalId(0), Key, IE_Pressed, 1.0f, false, FPlatformTime::Cycles64()));
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
											 [this, Key, Viewport](float)
											 {
												 InputKey(FInputKeyEventArgs(Viewport, FInputDeviceId::CreateFromInternalId(0), Key,
													 IE_Released, 0.0f, false, FPlatformTime::Cycles64()));
												 return false;
											 }),
		HoldSeconds);
}
#endif
