#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

#include "CenizaAdventureScreens.h"
#include "CenizaDialogue.h"
#include "CenizaEconomy.h"
#include "CenizaScreenFlow.h"
#include "CenizaScreens.h"
#include "CenizaZoneSubsystem.h"

class ACenizaPlayerController;
class FCenizaInputWatcher;
class SBox;
class SCenizaScreen;
class SWidget;
class UCenizaAdventureSubsystem;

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

	/** A conversation, a sign or a shop of the zone, over the game. */
	void OpenPanel(const FCenizaZonePanelRequest& Request);

	void OpenInventory();

	void ClosePanel();

	/** True while one of those is open (also under the pause menu): the game waits. */
	bool IsPanelOpen() const { return PanelView != EPanelView::None; }

	/** The window got the focus back: put the focus on a button again. */
	void RefocusMenu();

	/** The pause key (or button) was pressed while the pause menu is up. True if the menu used it. */
	bool HandlePauseKeyInMenu(const FKey& Key);

private:
	enum class EPanelView : uint8
	{
		None,
		Dialogue,
		Sign,
		Shop,
		Inventory,
	};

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

	/** CenizaScreenHost.cpp: the choices of the start screen. */
	FCenizaStartView MakeStartView(const FCenizaUiContext& Context) const;
	void ChooseNewGame();
	void ClearData();

	/** CenizaScreenHostPanels.cpp. */
	TSharedPtr<SCenizaScreen> MakePanel(const FCenizaUiContext& Context);
	FCenizaShopView MakeShopView(const FCenizaUiContext& Context);
	FCenizaInventoryView MakeInventoryView(const FCenizaUiContext& Context);
	bool HandlePanelKey(const FKey& Key);
	void NextLine();
	void BuyLine(int32 Index);
	void SellPotion();
	void Drink();
	UCenizaZoneSubsystem* GetZone() const;
	UCenizaAdventureSubsystem* GetAdventure() const;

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
	/** The data was just cleared: the start screen says so. */
	bool bDataCleared = false;

	EPanelView PanelView = EPanelView::None;
	FCenizaZonePanelRequest Panel;
	Ceniza::FDialogueCursor Talk;
	TArray<Ceniza::FShopOffer> Offers;
	FText PanelFeedback;
	/** Button of the shop that keeps the focus when it is drawn again. */
	int32 PanelFocus = 0;
};
