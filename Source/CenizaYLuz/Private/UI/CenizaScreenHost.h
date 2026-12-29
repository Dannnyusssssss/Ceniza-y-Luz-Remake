#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

#include "CenizaBag.h"
#include "CenizaDialogue.h"
#include "CenizaDialogueText.h"
#include "CenizaEconomy.h"
#include "CenizaPanelRules.h"
#include "CenizaPause.h"
#include "CenizaScreenFlow.h"
#include "CenizaTalisman.h"
#include "CenizaUiContext.h"
#include "CenizaZoneSubsystem.h"

#include "Kit/CenizaKit.h"

#include "Front/SCenizaMenuPage.h"
#include "Pause/SCenizaPausePage.h"

class ACenizaPlayerController;
class FCenizaUiInputReader;
class FCenizaUiStack;
class SCenizaBootFade;
class SCenizaBootIntro;
class SCenizaDialoguePage;
class SCenizaInventoryPage;
class SCenizaReminder;
class SCenizaSelectPage;
class SCenizaSelector;
class SCenizaSettingsPage;
class SCenizaShopPage;
class SWidget;
class UCenizaAdventureSubsystem;

/**
 * Shows the screen that belongs to the game's state: notice, start, character choice, pause, defeat and the panels of the
 * adventure, with the settings and the yes/no questions over them. Which screen comes after which is Ceniza::FScreenFlow;
 * what each one looks like is its page, built with the pieces of UI/Kit and held on one stack. The host switches the player
 * controller between menu and game input. None of the screens has a timer.
 *
 * Over all of them go, at the start of the game, the opening with the logotype (SCenizaBootIntro) and, on later starts, the
 * reminder of the notice (SCenizaReminder). Behind the front screens stands the menu stage (ACenizaMenuStage), only while
 * nobody is playing.
 */
class FCenizaScreenHost : public TSharedFromThis<FCenizaScreenHost>
{
public:
	explicit FCenizaScreenHost(ACenizaPlayerController& InController);
	~FCenizaScreenHost();

	/** Puts the screens in the game window. False if there is no window to put them in. */
	bool Install();
	void Remove();

	/**
	 * Starts at the notice, or at the title if it was already accepted (or, with bSkipMenus, straight in the game). With
	 * bBootIntro the opening with the logotype plays first: only at the start of the game.
	 */
	void Begin(bool bSkipMenus, bool bBootIntro);

	/** The device in use, for what is drawn outside the screens (the HUD). */
	TSharedRef<FCenizaUiDevice> GetDevice() const { return Device; }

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

	/** Development: the opening held still at a moment, or put away with a negative one. */
	void DebugHoldIntro(double Seconds);

	/** Development: the player's text size. False (nothing touched) without a throwaway -userdir: it is saved. */
	bool DebugSetTextSize(Ceniza::ETextSize TextSize);
#endif

	/** Starts at the start screen (the player comes back from the arena; the notice was already read). */
	void BeginAtStart();

	/** The player was defeated: the death screen. */
	void ShowDeath();

	/** The player retries: the death screen goes away. */
	void HideDeath();

	/** The game paused: show the pause menu, which says why if the player did not ask for it. */
	void ShowPause(Ceniza::EPauseReason Reason);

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
	/** The menus take the input (the screen takes the focus as it is pushed) or give it back to the game. */
	void EnterMenuInput();
	void LeaveMenuInput();
	FCenizaUiContext MakeContext() const;
	/** What the pieces of the kit need, with the player's text size and motion settings. */
	FCenizaKit MakeKit() const;
	bool IsKitScreenUp() const;

	/** A yes/no question over the screen on top, with the focus on No. One at a time. */
	void Ask(const FText& Title, const FText& Message, const FText& Yes, const FText& No, bool bDangerous, TFunction<void()> OnYes);

	/** CenizaScreenHostPause.cpp: the pause, what opens from it, and the defeat. */
	void ShowPauseMenu();
	FCenizaPauseView MakePauseView() const;
	void ChooseInPause(ECenizaPauseItem Item);
	void ShowControls();
	void OpenInventoryFromPause();
	void ShowDeathMenu();
	/** "Retry" or "Back to the start" of the defeat: not taken in the first moment. */
	void ChooseAfterDeath(bool bRetry);
	/** The question before leaving the game: when it was saved and what is lost. */
	void AskToStart(const TCHAR* TitleKey);

	/** CenizaScreenHostSettings.cpp: the settings, what opens from them and the clearing of the data. */
	void OpenSettings();
	void CloseSettings();
	void ReadNoticeAgain();
	void CloseNotice();
	void AskClearData();

	/** CenizaScreenHostStart.cpp: the front of the game (notice, title menu, credits) and the scene behind it. */
	void ShowFront();
	void UpdateScene();
	TSharedRef<SCenizaPage> MakeNotice();
	void AcceptNotice();
	void PlayIntro();
	bool IsIntroPlaying() const;
	/** The reminder of the notice, on the title, once the opening is over. */
	void ShowReminderIfDue();
	FCenizaMenuView MakeMenuView() const;
	TArray<FText> DescribeSave(const Ceniza::FSaveSummary& Summary, const FString& SavePath) const;
	void ChooseInMenu(ECenizaMenuItem Item);
	void ContinueSaved();
	void AskNewGame();
	void AskQuit();
	/** The same question, over the title menu only and written with text keys. */
	void AskOnMenu(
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

	/** CenizaScreenHostPanels.cpp: the panels of the adventure, their keys and the text of conversations and signs. */
	void ShowPanel();
	bool HandlePanelKey(const FKey& Key);
	/** Cuts the current line or sign into pages and starts showing the first. */
	void StartText();
	void ShowText();
	void RefreshText();
	void AdvanceText();
	int32 GetShownText() const;
	static double GetUiTime();
	UCenizaZoneSubsystem* GetZone() const;
	UCenizaAdventureSubsystem* GetAdventure() const;

	/** CenizaScreenHostShop.cpp. */
	void ResetShop();
	void ShowShop();
	void RefreshShop();
	void FocusShopRow(int32 Index);
	void SetShopTab(int32 Tab);
	/** A row was confirmed: the question before dealing. */
	void PressShopRow(int32 Index);
	void MakeDeal(int32 Index, TWeakPtr<SCenizaSelector> Selector);
	void CloseDeal();

	/** CenizaScreenHostBag.cpp. */
	void ShowBag();
	void RefreshBag();
	void FocusBagCell(int32 Index);
	void SetBagTab(int32 Tab);
	/** A slot or a cell was confirmed: drinking a potion, wearing a talisman or taking it off. */
	void PressBagCell(int32 Index);
	/** Both slots are taken: which talisman Item takes the place of. */
	void AskReplacement(FName Item);
	void ReplaceInBag(FName Worn, FName Item);
	/** What a change of the talismans says, and the inventory drawn again. */
	void TellTalisman(Ceniza::ETalismanResult Result, const TCHAR* Key, FName Item);

	ACenizaPlayerController& Controller;
	Ceniza::FScreenFlow Flow;

	TSharedPtr<SWidget> Root;
	TSharedPtr<FCenizaUiInputReader> Input;
	TSharedPtr<FCenizaUiStack> Stack;
	TSharedRef<FCenizaUiDevice> Device = MakeShared<FCenizaUiDevice>();
	TSharedPtr<SCenizaBootFade> BootFade;
	TSharedPtr<SCenizaBootIntro> BootIntro;
	TSharedPtr<SCenizaReminder> Reminder;
	bool bReminderDue = false;
	TWeakPtr<SCenizaMenuPage> MenuPage;
	TWeakPtr<SCenizaSelectPage> SelectPage;
	/** The row of the title menu to come back to. */
	ECenizaMenuItem MenuFocus = ECenizaMenuItem::Default;

	TWeakPtr<SCenizaPausePage> PausePage;
	TWeakPtr<SCenizaSettingsPage> SettingsPage;
	/** The yes/no question on screen, if any. */
	TWeakPtr<SCenizaPage> Question;
	/** The row of the pause menu to come back to. */
	ECenizaPauseItem PauseFocus = ECenizaPauseItem::Resume;
	Ceniza::EPauseReason PauseReason = Ceniza::EPauseReason::Player;
	/** The attack pressed while falling must not choose. */
	Ceniza::FConfirmGuard DeathGuard;

	bool bInstalled = false;
	/** The choice of character that is open is for the practice arena (not the adventure). */
	bool bArenaIntent = false;
	bool bCorruptNoticeDone = false;
	/** The data was just cleared: the title menu says so. */
	bool bDataCleared = false;

	EPanelView PanelView = EPanelView::None;
	FCenizaZonePanelRequest Panel;
	Ceniza::FDialogueCursor Talk;
	/** The pages of the line or sign on screen, and the text size they were cut for. */
	Ceniza::FPagedText Paged;
	Ceniza::ETextSize PagedSize = Ceniza::ETextSize::Normal;
	/** No deal or drink by a quick second press. */
	Ceniza::FConfirmGuard DealGuard;
	TArray<Ceniza::FShopOffer> Offers;
	TArray<Ceniza::FBagCell> Bag;
	/** What the last deal or drink said. */
	FText PanelFeedback;
	/** Open tab and focused item of the shop and the inventory, kept while they are drawn again. */
	int32 ShopTab = 0;
	int32 ShopFocus = 0;
	int32 BagTab = 0;
	int32 BagFocus = 0;
	/** Slots of talismans drawn over the grid of the open tab: the focus and the presses count them first. */
	int32 BagSlots = 0;
	/** The balance last shown in the shop, to count from it. */
	int64 SparksShown = 0;
	TWeakPtr<SCenizaDialoguePage> DialoguePage;
	TWeakPtr<SCenizaShopPage> ShopPage;
	TWeakPtr<SCenizaInventoryPage> BagPage;
};
