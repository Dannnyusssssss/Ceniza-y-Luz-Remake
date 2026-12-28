#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

#include "CenizaAdventureScreens.h"
#include "CenizaDialogue.h"
#include "CenizaEconomy.h"
#include "CenizaScreenFlow.h"
#include "CenizaScreens.h"
#include "CenizaZoneSubsystem.h"

#include "Kit/CenizaKit.h"

#include "Front/SCenizaMenuPage.h"

class ACenizaPlayerController;
class FCenizaUiInputReader;
class FCenizaUiStack;
class SBox;
class SCenizaBootFade;
class SCenizaScreen;
class SCenizaSelectPage;
class SWidget;
class UCenizaAdventureSubsystem;

/**
 * Shows the screen that belongs to the game's state: notice, start, character choice, pause (and the settings and the yes/no
 * questions over them). Which screen comes after which is Ceniza::FScreenFlow; what each one looks like is CenizaScreens. The
 * host puts the screens in the game window, gives them the focus (so they work with the keyboard and the gamepad as well as the
 * mouse) and switches the player controller between menu and game input. None of the screens has a timer.
 *
 * Each screen belongs to one of two layers, never both: the screens built with the pieces of UI/Kit (the notice, the title
 * menu, the credits, the choice of character and their questions) go on its stack, where the text styles carry the text size; the others
 * (CenizaScreens and the panels) sit under a scaler that enlarges them whole by that setting. Behind the front screens stands the menu
 * stage (ACenizaMenuStage), only while nobody is playing.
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

	bool IsPlaying() const { return Flow.IsPlaying() && !IsKitScreenUp(); }

	bool IsMenuUp() const { return Flow.IsMenuUp() || IsKitScreenUp(); }

	Ceniza::EScreen GetScreen() const { return Flow.Get(); }

#if !UE_BUILD_SHIPPING
	/** Development: the sample screen of the kit (or its sample question) over the game, which waits. */
	void ShowUiTest(bool bModal, Ceniza::ETextSize TextSize, TOptional<Ceniza::EUiDevice> ForcedDevice);
	void HideUiTest();

	/**
	 * Development: a front screen with made-up data, for pictures. Only with a throwaway -userdir: it writes settings and a
	 * saved game. False (and nothing touched) without one or for an unknown screen.
	 */
	bool DebugShowFront(const FString& Screen, Ceniza::ETextSize TextSize);
	/** The choice of character in one of its made-up states (part of DebugShowFront). */
	void DebugShowSelect(const FString& Screen);
#endif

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
	/** CenizaScreenHostActions.cpp: what the screens of the older layer ask for. */
	FCenizaScreenActions MakeActions();
	/** What the pieces of the kit need, with the player's text size and motion settings. */
	FCenizaKit MakeKit() const;
	bool IsKitScreenUp() const;

	/** CenizaScreenHostOverlays.cpp: the settings and the yes/no questions over a screen. */
	void OpenSettings();
	void CloseSettings();
	void ShowConfirm(const FText& Message, const FText& Yes, const FText& No, TFunction<void()> OnYes);
	void CloseConfirm();

	/** CenizaScreenHostStart.cpp: the front of the game (notice, title menu, credits) and the scene behind it. */
	void ShowFront();
	void UpdateScene();
	TSharedRef<SCenizaPage> MakeNotice();
	void AcceptNotice(bool bFull);
	FCenizaMenuView MakeMenuView() const;
	TArray<FText> DescribeSave(const Ceniza::FSaveSummary& Summary, const FString& SavePath) const;
	void ChooseInMenu(ECenizaMenuItem Item);
	void ContinueSaved();
	void AskNewGame();
	void AskQuit();
	/** A yes/no question of the kit over the menu, with the focus on No. */
	void Ask(
		const TCHAR* TitleKey, const TCHAR* MessageKey, const TCHAR* YesKey, const TCHAR* NoKey, bool bDangerous, TFunction<void()> OnYes);
	void ShowCredits();
	/** On to the choice of character, for the adventure or for the practice arena. */
	void ChooseCharacter(bool bForArena);
	void ClearData();

	/** CenizaScreenHostSelect.cpp: the choice between the twins, its question and the start of the game. */
	TSharedRef<SCenizaPage> MakeSelectPage();
	void AskChoice(int32 Twin);
	void AcceptChoice(int32 Twin);
	void StartChosen(int32 Twin);
	void LeaveSelect();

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
	TSharedPtr<FCenizaUiInputReader> Input;
	TSharedPtr<FCenizaUiStack> Stack;
	TSharedRef<FCenizaUiDevice> Device = MakeShared<FCenizaUiDevice>();
	TSharedPtr<SCenizaBootFade> BootFade;
	TWeakPtr<SCenizaMenuPage> MenuPage;
	TWeakPtr<SCenizaSelectPage> SelectPage;
	/** The row of the title menu to come back to. */
	ECenizaMenuItem MenuFocus = ECenizaMenuItem::Default;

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
	/** The data was just cleared: the title menu says so. */
	bool bDataCleared = false;

	EPanelView PanelView = EPanelView::None;
	FCenizaZonePanelRequest Panel;
	Ceniza::FDialogueCursor Talk;
	TArray<Ceniza::FShopOffer> Offers;
	FText PanelFeedback;
	/** Button of the shop that keeps the focus when it is drawn again. */
	int32 PanelFocus = 0;
};
