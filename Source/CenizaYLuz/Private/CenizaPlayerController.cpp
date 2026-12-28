#include "CenizaPlayerController.h"

#include "Camera/CameraActor.h"
#include "CenizaCharacterAssets.h"
#include "CenizaDisplaySettings.h"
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
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputAction.h"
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
	DeviceHandle = IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddUObject(
		this, &ACenizaPlayerController::OnInputDeviceChanged);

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
				const bool bSkipMenus =
					(Session && Session->WasCharacterForced()) || Entry == ECenizaEntry::Arena || Entry == ECenizaEntry::Adventure;
				// The opening with the logotype belongs to the start of the game, never to coming back to the menu.
				Screens->Begin(bSkipMenus, !bSkipMenus && Session && Session->TakeBootIntro());
			}
			Hud = MakeShared<FCenizaHud>(*this, Screens->GetDevice());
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
	IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().Remove(DeviceHandle);
	DeviceHandle.Reset();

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
	if (IsTravelling() || (!IsGameplayActive() && !PauseState.IsPaused()))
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
	if (!IsGameplayActive() || IsTravelling())
	{
		// A menu has no game running behind it: nothing to pause. On a journey the pause waits for its end.
		return;
	}
	PauseState.OnFocusLost();
	UE_LOG(LogCenizaPause, Log, TEXT("The window lost the focus: game paused."));
	ApplyPauseState();
}

void ACenizaPlayerController::OnInputDeviceChanged(EInputDeviceConnectionState NewState, FPlatformUserId User, FInputDeviceId Device)
{
	// The keyboard and mouse never go away: what does is a gamepad.
	if (NewState == EInputDeviceConnectionState::Disconnected)
	{
		PauseForLostGamepad(Screens.IsValid() && Screens->GetDevice()->Get() == EUiDevice::Gamepad);
	}
}

void ACenizaPlayerController::PauseForLostGamepad(bool bGamepadInUse)
{
	if (IsTravelling())
	{
		bGamepadLostOnTravel |= bGamepadInUse;
		return;
	}
	if (ShouldPauseForGamepadLoss(bGamepadInUse, IsGameplayActive()))
	{
		PauseState.OnGamepadLost();
		UE_LOG(LogCenizaPause, Log, TEXT("The gamepad in use went away: game paused."));
		ApplyPauseState();
	}
}

#if !UE_BUILD_SHIPPING
void ACenizaPlayerController::DebugLoseGamepad()
{
	if (Screens.IsValid())
	{
		Screens->GetDevice()->State.OnKey(true, true, FVector2D::ZeroVector);
	}
	PauseForLostGamepad(true);
}
#endif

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
			Screens->ShowPause(PauseState.GetReason());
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
	if (!IsGameplayActive() || IsTravelling() || !Zone)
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
	if (Screens.IsValid() && IsGameplayActive() && !IsTravelling() && Hero && !Hero->IsDefeated())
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
