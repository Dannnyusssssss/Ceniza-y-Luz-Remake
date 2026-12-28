#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

#include "CenizaPause.h"

#include "CenizaPlayerController.generated.h"

class FCenizaHud;
class FCenizaScreenHost;
#if !UE_BUILD_SHIPPING
class FCenizaDebugOverlay;
#endif

/**
 * Player controller: installs the input context, keeps the camera on the character, shows the screens and handles the pause.
 *
 * Screens: the notice, the start screen and the choice of character come before the game; the pause menu comes over it. The
 * screens are built in code (FCenizaScreenHost) and work with keyboard, mouse and gamepad.
 *
 * Pause: losing the window focus, or the gamepad in use, pauses the game and getting it back does NOT resume it; the pause
 * key (Escape or P by default) toggles it, and the pause menu explains why the game is paused.
 */
UCLASS()
class CENIZAYLUZ_API ACenizaPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ACenizaPlayerController();
	virtual ~ACenizaPlayerController() override;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void SetViewTarget(
		AActor* NewViewTarget, FViewTargetTransitionParams TransitionParams = FViewTargetTransitionParams()) override;

	/** The pause rules in force (the menu reads it to say why the game is paused). */
	const Ceniza::FPauseState& GetPauseState() const { return PauseState; }

	/** Lets camera actors of the level take the view (cutscenes). Off by default: the character's camera is the only one. */
	void SetCameraActorTargetsAllowed(bool bAllowed) { bAllowCameraActorTargets = bAllowed; }

	/** The player resumes by an explicit action (a menu button). */
	void ResumeGame();

	/** A new game with this twin: it is saved and the level of the first zone opens. */
	void StartNewAdventure(FName CharacterId);

	/** The saved game goes on in its zone. False if there is none that can be used. */
	bool ContinueAdventure();

	/** A screen of the adventure (conversation, shop, inventory) opened or closed: the game waits while one is up. */
	void OnPanelChanged();

	/** The pause key while one of those screens is up: the pause menu comes over it. */
	void PauseFromPanel();

	/** The player chose the practice arena and a character: the arena level opens and the game starts in it at once. */
	void StartArenaSession(FName CharacterId);

	/** The death screen's "Retry": full health; in a zone, back to the beacon; in the arena, the wave starts over. */
	void RetryAfterDeath();

	/** True while the game runs behind no menu (the HUD shows only then). */
	bool IsGameplayActive() const;

	/** From the pause menu to the start screen: the game is left and the character goes away. */
	void ReturnToStart();

	/** A journey between levels ended and the control is back: what was held on the way is let go. */
	void OnTravelEnded();

	/** The window lost the focus during a journey: the pause that waited for its end. */
	void PauseForLostFocus();

	/** Quits the game. */
	void QuitGame();

	/** Row name of the character chosen for this session. */
	FName GetChosenCharacter() const;

#if !UE_BUILD_SHIPPING
	/** Development: toggles the debug panel. */
	void ToggleDebugOverlay();

	/** Development: presses and releases a key as if the player did (menus take it through Slate, the game through the player input). */
	void DebugPressKey(const FKey& Key);

	/** Development: the gamepad in use goes away, as when it is unplugged. */
	void DebugLoseGamepad();

	/** Development: the screens, for the console commands that open samples of the interface. Null with no window. */
	FCenizaScreenHost* DebugGetScreens() const { return Screens.Get(); }
#endif

private:
	void OnPauseKey();
	void OnInteractKey();
	void OnInventoryKey();
	/** CenizaPlayerControllerTravel.cpp. */
	class UCenizaTravelSubsystem* GetJourneys() const;
	bool IsTravelling() const;
	void OnApplicationActivationChanged(bool bIsActive);
	void OnInputDeviceChanged(EInputDeviceConnectionState NewState, FPlatformUserId User, FInputDeviceId Device);
	/** The pause for a gamepad that went away, if it was playing the game. */
	void PauseForLostGamepad(bool bGamepadInUse);
	void ApplyPauseState();
	void ShowDeathScreen();
	void WatchHero(APawn* Hero);

	Ceniza::FPauseState PauseState;
	FDelegateHandle ActivationHandle;
	FDelegateHandle DeviceHandle;
	/** The gamepad in use went away during a journey: the pause waits for its end. */
	bool bGamepadLostOnTravel = false;
	TSharedPtr<FCenizaScreenHost> Screens;
	TSharedPtr<FCenizaHud> Hud;
#if !UE_BUILD_SHIPPING
	TSharedPtr<FCenizaDebugOverlay> DebugOverlay;
#endif
	bool bAllowCameraActorTargets = false;
};
