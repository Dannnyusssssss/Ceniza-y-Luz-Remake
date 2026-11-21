#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

#include "CenizaScreenFlow.h"
#include "CenizaScreens.h"

class ACenizaPlayerController;
class FCenizaInputWatcher;
class SBox;
class SCenizaScreen;
class SWidget;

/**
 * Shows the screen that belongs to the game's state: notice, start, character choice, pause (and the settings and the yes/no
 * questions over them). Which screen comes after which is Ceniza::FScreenFlow; what each one looks like is CenizaScreens. The
 * host puts the screens in the game window, gives them the focus (so they work with the keyboard and the gamepad as well as the
 * mouse), switches the player controller between menu and game input, and rescales everything by the text size setting.
 * None of the screens has a timer.
 */
class FCenizaScreenHost : public TSharedFromThis<FCenizaScreenHost>
{
public:
	explicit FCenizaScreenHost(ACenizaPlayerController& InController);
	~FCenizaScreenHost();

	/** Puts the screens in the game window. False if there is no window to put them in. */
	bool Install();
	void Remove();

	/** Starts at the notice (or, with bSkipMenus, straight in the game). */
	void Begin(bool bSkipMenus);

	bool IsPlaying() const { return Flow.IsPlaying(); }

	bool IsMenuUp() const { return Flow.IsMenuUp(); }

	Ceniza::EScreen GetScreen() const { return Flow.Get(); }

	/** Starts at the start screen (the player comes back from the arena; the notice was already read). */
	void BeginAtStart();

	/** The player was defeated: the death screen. */
	void ShowDeath();

	/** The player retries: the death screen goes away. */
	void HideDeath();

	/** The game paused: show the pause menu. */
	void ShowPause(bool bByFocusLoss);

	/** The game resumed: the menu goes away. */
	void HidePause();

	/** The player left the game for the start screen (the controller already ended the session). */
	void OnReturnedToStart();

	/** The window got the focus back: put the focus on a button again. */
	void RefocusMenu();

	/** The pause key (or button) was pressed while the pause menu is up. True if the menu used it. */
	bool HandlePauseKeyInMenu(const FKey& Key);

private:
	void Show();
	void ApplyInputMode(const TSharedPtr<SWidget>& WidgetToFocus);
	void FocusWidget(const TSharedPtr<SWidget>& Widget);
	void RefreshTextScale();
	FCenizaUiContext MakeContext() const;
	FCenizaScreenActions MakeActions();

	void OpenSettings();
	void CloseSettings();
	void ShowConfirm(const FText& Message, const FText& Yes, const FText& No, TFunction<void()> OnYes);
	void CloseConfirm();

	ACenizaPlayerController& Controller;
	Ceniza::FScreenFlow Flow;

	TSharedPtr<SWidget> Root;
	TSharedPtr<SBox> ScreenBox;
	TSharedPtr<SBox> SettingsBox;
	TSharedPtr<SBox> ConfirmBox;
	TSharedPtr<SCenizaScreen> CurrentScreen;
	TSharedPtr<FCenizaInputWatcher> Watcher;

	/** The button that had the focus before the settings or a question opened, to give it back. */
	TWeakPtr<SWidget> FocusBeforeSettings;
	TWeakPtr<SWidget> FocusBeforeConfirm;
	/** The widget that gets the focus back if it is lost: the default one of the screen, dialog or settings on top. */
	TWeakPtr<SWidget> TopDefaultFocus;

	float TextScale = 1.0f;
	bool bInstalled = false;
	bool bFocusLossPause = false;
	/** The choice of character that is open is for the practice arena (not the adventure). */
	bool bArenaIntent = false;
	bool bConfirmOpen = false;
	bool bCorruptNoticeDone = false;
};
