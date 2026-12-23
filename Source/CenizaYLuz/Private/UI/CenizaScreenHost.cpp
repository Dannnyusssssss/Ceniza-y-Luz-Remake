#include "CenizaScreenHost.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaColorVision.h"
#include "CenizaDisplaySettings.h"
#include "CenizaPlayerController.h"
#include "CenizaSettingsChoices.h"
#include "CenizaSettingsStorage.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTextSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "SCenizaScreen.h"
#include "SCenizaSettingsScreen.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SOverlay.h"

using namespace Ceniza;

DEFINE_LOG_CATEGORY_STATIC(LogCenizaScreens, Log, All);

namespace
{
	/** Draw order of the screens in the game window (above the game, below the debug overlay). */
	constexpr int32 ScreensZOrder = 10;
} // namespace

/** Sees every key before the widgets: tells the texts which device the player is using and lets the pause key close the pause menu. */
class FCenizaInputWatcher : public IInputProcessor
{
public:
	TFunction<bool(const FKeyEvent&)> OnKeyDown;

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		return OnKeyDown ? OnKeyDown(InKeyEvent) : false;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("CenizaInputWatcher"); }
};

FCenizaScreenHost::FCenizaScreenHost(ACenizaPlayerController& InController) : Controller(InController) {}

FCenizaScreenHost::~FCenizaScreenHost()
{
	Remove();
}

FCenizaUiContext FCenizaScreenHost::MakeContext() const
{
	FCenizaUiContext Context;
	if (UGameInstance* Instance = Controller.GetGameInstance())
	{
		Context.Texts = Instance->GetSubsystem<UCenizaTextSubsystem>();
		Context.Settings = Instance->GetSubsystem<UCenizaSettingsSubsystem>();
	}
	return Context;
}

bool FCenizaScreenHost::Install()
{
	if (bInstalled)
	{
		return true;
	}
	if (!FSlateApplication::IsInitialized() || !GEngine || !GEngine->GameViewport)
	{
		return false;
	}

	SAssignNew(Root, SDPIScaler)
		.DPIScale_Lambda([this]()
			{ return TextScale; })[SNew(SOverlay) + SOverlay::Slot()[SAssignNew(ScreenBox, SBox)] +
								   SOverlay::Slot()[SAssignNew(SettingsBox, SBox)] + SOverlay::Slot()[SAssignNew(ConfirmBox, SBox)]];
	Root->SetVisibility(EVisibility::Collapsed);
	GEngine->GameViewport->AddViewportWidgetContent(Root.ToSharedRef(), ScreensZOrder);

	Watcher = MakeShared<FCenizaInputWatcher>();
	Watcher->OnKeyDown = [this](const FKeyEvent& Event)
	{
		const FCenizaUiContext Context = MakeContext();
		if (Context.Texts)
		{
			Context.Texts->SetUsingGamepad(Event.GetKey().IsGamepadKey());
		}
		return !Event.IsRepeat() && HandlePauseKeyInMenu(Event.GetKey());
	};
	FSlateApplication::Get().RegisterInputPreProcessor(Watcher);

	bInstalled = true;
	RefreshTextScale();
	return true;
}

void FCenizaScreenHost::Remove()
{
	if (!bInstalled)
	{
		return;
	}
	bInstalled = false;
	if (Watcher.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(Watcher);
	}
	Watcher.Reset();
	if (Root.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Root.ToSharedRef());
	}
	Root.Reset();
	ScreenBox.Reset();
	SettingsBox.Reset();
	ConfirmBox.Reset();
	CurrentScreen.Reset();
}

void FCenizaScreenHost::Begin(bool bSkipMenus)
{
	Flow.Begin(bSkipMenus);
	Show();
}

void FCenizaScreenHost::BeginAtStart()
{
	Flow.BeginAtStart();
	Show();
}

void FCenizaScreenHost::ShowDeath()
{
	if (Flow.Die())
	{
		Show();
	}
}

void FCenizaScreenHost::HideDeath()
{
	if (Flow.Retry())
	{
		Show();
	}
}

void FCenizaScreenHost::RefreshTextScale()
{
	const FCenizaUiContext Context = MakeContext();
	const ETextSize Size = Context.Settings ? Context.Settings->GetSettings().TextSize : ETextSize::Normal;
	TextScale = static_cast<float>(GetTextScale(Size));
}

FCenizaScreenActions FCenizaScreenHost::MakeActions()
{
	FCenizaScreenActions Actions;
	Actions.NoticeAccepted = [this]()
	{
		Flow.Advance();
		Show();
	};
	Actions.StartPressed = [this]() { ChooseNewGame(); };
	Actions.ContinuePressed = [this]()
	{
		if (Flow.Get() != EScreen::Start)
		{
			return;
		}
		if (!Controller.ContinueAdventure())
		{
			// The file stopped being usable since the screen was drawn: draw it again, with the warning.
			Show();
		}
	};
	if (Flow.Get() == EScreen::Start)
	{
		Actions.ClearData = [this]()
		{
			const FCenizaUiContext Context = MakeContext();
			ShowConfirm(Context.T("Settings.ClearConfirm"), Context.T("Settings.ClearYes"), Context.T("Settings.ClearNo"),
				[this]() { ClearData(); });
		};
	}
	Actions.ArenaPressed = [this]()
	{
		bArenaIntent = true;
		Flow.Advance();
		Show();
	};
	Actions.RetryPressed = [this]() { Controller.RetryAfterDeath(); };
	Actions.OpenSettings = [this]() { OpenSettings(); };
	Actions.QuitRequested = [this]()
	{
		const FCenizaUiContext Context = MakeContext();
		ShowConfirm(
			Context.T("Menu.QuitConfirm"), Context.T("Menu.QuitYes"), Context.T("Menu.QuitNo"), [this]() { Controller.QuitGame(); });
	};
	Actions.CharacterChosen = [this](FName CharacterId)
	{
		if (Flow.Get() != EScreen::Select)
		{
			return;
		}
		Flow.Advance();
		if (bArenaIntent)
		{
			// The arena is its own level: it opens with this character and the game starts there at once.
			Controller.StartArenaSession(CharacterId);
		}
		else
		{
			Controller.StartNewAdventure(CharacterId);
		}
		Show();
	};
	Actions.SelectBack = [this]()
	{
		Flow.Back();
		Show();
	};
	Actions.Resume = [this]() { Controller.ResumeGame(); };
	Actions.ToStartRequested = [this]()
	{
		const FCenizaUiContext Context = MakeContext();
		ShowConfirm(Context.T("Pause.ToStartConfirm"), Context.T("Pause.ToStartYes"), Context.T("Pause.ToStartNo"),
			[this]() { Controller.ReturnToStart(); });
	};
	Actions.SettingsClosed = [this]() { CloseSettings(); };
	Actions.Confirm = [this](const FText& Message, const FText& Yes, const FText& No, TFunction<void()> OnYes)
	{ ShowConfirm(Message, Yes, No, MoveTemp(OnYes)); };
	Actions.TextScaleChanged = [this]() { RefreshTextScale(); };
	return Actions;
}

void FCenizaScreenHost::Show()
{
	if (!bInstalled)
	{
		return;
	}
	const FCenizaUiContext Context = MakeContext();
	const FCenizaScreenActions Actions = MakeActions();

	ConfirmBox->SetContent(SNullWidget::NullWidget);
	SettingsBox->SetContent(SNullWidget::NullWidget);
	ScreenBox->SetEnabled(true);
	ScreenBox->SetVisibility(EVisibility::SelfHitTestInvisible);
	bConfirmOpen = false;

	TSharedPtr<SCenizaScreen> Screen;
	switch (Flow.Get())
	{
		case EScreen::Notice:
			Screen = CenizaScreens::MakeNotice(Context, Actions);
			break;
		case EScreen::Start:
			Screen = CenizaScreens::MakeStart(Context, Actions, MakeStartView(Context));
			break;
		case EScreen::Select:
			Screen = CenizaScreens::MakeSelect(Context, Actions, Controller.GetChosenCharacter());
			break;
		case EScreen::Paused:
			Screen = CenizaScreens::MakePause(Context, Actions, bFocusLossPause);
			break;
		case EScreen::Dead:
		{
			const UWorld* World = Controller.GetWorld();
			const UCenizaArenaSubsystem* Arena = World ? World->GetSubsystem<UCenizaArenaSubsystem>() : nullptr;
			Screen = CenizaScreens::MakeDeath(Context, Actions, Arena && Arena->IsWaveMode());
			break;
		}
		case EScreen::Panel:
			Screen = MakePanel(Context);
			break;
		case EScreen::Playing:
			break;
	}

	CurrentScreen = Screen;
	TopDefaultFocus = Screen.IsValid() ? Screen->GetDefaultFocus() : nullptr;
	ScreenBox->SetContent(Screen.IsValid() ? Screen.ToSharedRef() : SNullWidget::NullWidget);
	Root->SetVisibility(Screen.IsValid() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed);
	ApplyInputMode(Screen.IsValid() ? Screen->GetDefaultFocus() : nullptr);
}

void FCenizaScreenHost::ApplyInputMode(const TSharedPtr<SWidget>& WidgetToFocus)
{
	if (!WidgetToFocus.IsValid())
	{
		// Back in the game: the game owns the input and the cursor is hidden.
		Controller.SetInputMode(FInputModeGameOnly());
		Controller.SetShowMouseCursor(false);
		return;
	}
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(WidgetToFocus);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Controller.SetInputMode(Mode);
	Controller.SetShowMouseCursor(true);
	FocusWidget(WidgetToFocus);
}

void FCenizaScreenHost::FocusWidget(const TSharedPtr<SWidget>& Widget)
{
	if (Widget.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetKeyboardFocus(Widget, EFocusCause::SetDirectly);
	}
}

void FCenizaScreenHost::ShowPause(bool bByFocusLoss)
{
	bFocusLossPause = bByFocusLoss;
	if (Flow.Pause())
	{
		Show();
	}
	else if (Flow.Get() == EScreen::Paused)
	{
		RefocusMenu();
	}
}

void FCenizaScreenHost::HidePause()
{
	// Back closes the settings first and then the pause menu itself.
	for (int32 Guard = 0; Guard < 2 && Flow.Get() == EScreen::Paused; ++Guard)
	{
		Flow.Back();
	}
	bFocusLossPause = false;
	Show();
}

FCenizaStartView FCenizaScreenHost::MakeStartView(const FCenizaUiContext& Context) const
{
	FCenizaStartView View;
	View.bCorruptSettings = Context.Settings && Context.Settings->WasSettingsFileCorrupt() && !bCorruptNoticeDone;
	View.bDataCleared = bDataCleared;
	if (UCenizaAdventureSubsystem* Adventure = GetAdventure())
	{
		const FCenizaSaveLoadResult Save = Adventure->ReadSave();
		View.bHasGame = Save.HasGame();
		if (Save.NeedsWarning())
		{
			View.SaveWarning = Save.Parse.bWasCorrupt ? TEXT("Save.Corrupt") : TEXT("Save.Repaired");
		}
	}
	return View;
}

void FCenizaScreenHost::ChooseNewGame()
{
	const auto Choose = [this]()
	{
		bArenaIntent = false;
		bDataCleared = false;
		Flow.Advance();
		Show();
	};
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	if (Adventure && Adventure->ReadSave().HasGame())
	{
		const FCenizaUiContext Context = MakeContext();
		ShowConfirm(Context.T("Menu.NewGameConfirm"), Context.T("Menu.NewGameYes"), Context.T("Menu.NewGameNo"), Choose);
		return;
	}
	Choose();
}

void FCenizaScreenHost::ClearData()
{
	const FCenizaUiContext Context = MakeContext();
	bool bCleared = false;
	if (UCenizaAdventureSubsystem* Adventure = GetAdventure())
	{
		bCleared = Adventure->DeleteGame();
	}
	if (Context.Settings)
	{
		bCleared = Context.Settings->ResetToDefaults() && bCleared;
		bCleared = CenizaSettingsStorage::DeleteCopies(CenizaSettingsStorage::GetDefaultPath()) && bCleared;
		const FSettings& Settings = Context.Settings->GetSettings();
		CenizaDisplay::Apply(Settings);
		CenizaColorVision::Apply(Settings.Colorblind);
	}
	RefreshTextScale();
	CloseSettings();
	bDataCleared = bCleared;
	Show();
}

void FCenizaScreenHost::RefocusMenu()
{
	if (!bInstalled || !Flow.IsMenuUp() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetKeyboardFocusedWidget();
	if (Focused.IsValid() && Focused->SupportsKeyboardFocus())
	{
		return;
	}
	if (TopDefaultFocus.IsValid())
	{
		ApplyInputMode(TopDefaultFocus.Pin());
	}
}

bool FCenizaScreenHost::HandlePauseKeyInMenu(const FKey& Key)
{
	// In a panel of the adventure Escape and the gamepad's B close it; the other pause keys open the pause menu over it.
	const bool bFromPanel = Flow.Get() == EScreen::Panel && Key != EKeys::Escape && Key != EKeys::Gamepad_FaceButton_Right;
	if ((Flow.Get() != EScreen::Paused && !bFromPanel) || Flow.IsSettingsOpen() || bConfirmOpen)
	{
		return false;
	}
	const FCenizaUiContext Context = MakeContext();
	if (!Context.Settings)
	{
		return false;
	}
	const FString Name = Key.GetFName().ToString();
	for (const FString& Slot : Context.Settings->GetSettings().Bindings.Get(EGameAction::Pause).Slots)
	{
		if (!Slot.IsEmpty() && Slot == Name)
		{
			if (bFromPanel)
			{
				Controller.PauseFromPanel();
			}
			else
			{
				Controller.ResumeGame();
			}
			return true;
		}
	}
	return false;
}

void FCenizaScreenHost::OpenSettings()
{
	if (!Flow.OpenSettings())
	{
		return;
	}
	FocusBeforeSettings = FSlateApplication::Get().GetKeyboardFocusedWidget();
	const FCenizaUiContext Context = MakeContext();
	const bool bShowCorrupt = Context.Settings && Context.Settings->WasSettingsFileCorrupt() && !bCorruptNoticeDone;
	TSharedRef<SCenizaSettingsScreen> Screen = SNew(SCenizaSettingsScreen, Context, MakeActions(), bShowCorrupt);
	SettingsBox->SetContent(Screen);
	// The screen below is hidden, so the navigation cannot reach its buttons.
	ScreenBox->SetVisibility(EVisibility::Collapsed);
	TopDefaultFocus = Screen->GetDefaultFocus();
	ApplyInputMode(Screen->GetDefaultFocus());
}

void FCenizaScreenHost::CloseSettings()
{
	if (!Flow.IsSettingsOpen())
	{
		return;
	}
	Flow.Back();
	SettingsBox->SetContent(SNullWidget::NullWidget);
	ScreenBox->SetVisibility(EVisibility::SelfHitTestInvisible);

	const FCenizaUiContext Context = MakeContext();
	const bool bHadNotice = Context.Settings && Context.Settings->WasSettingsFileCorrupt() && !bCorruptNoticeDone;
	// The player has seen the settings: the damaged-file notice on the start screen is done.
	bCorruptNoticeDone = true;
	if (bHadNotice && Flow.Get() == EScreen::Start)
	{
		Show();
		return;
	}
	const TSharedPtr<SWidget> Back = FocusBeforeSettings.Pin();
	const TSharedPtr<SWidget> Target = Back.IsValid() ? Back : (CurrentScreen.IsValid() ? CurrentScreen->GetDefaultFocus() : nullptr);
	TopDefaultFocus = Target;
	ApplyInputMode(Target);
}

void FCenizaScreenHost::ShowConfirm(const FText& Message, const FText& Yes, const FText& No, TFunction<void()> OnYes)
{
	if (bConfirmOpen)
	{
		return;
	}
	bConfirmOpen = true;
	FocusBeforeConfirm = FSlateApplication::Get().GetKeyboardFocusedWidget();
	// What is under the question cannot be reached while it is open.
	ScreenBox->SetEnabled(false);
	SettingsBox->SetEnabled(false);

	TSharedRef<SCenizaScreen> Dialog = CenizaScreens::MakeConfirm(
		Message, Yes, No,
		[this, OnYes]()
		{
			CloseConfirm();
			OnYes();
		},
		[this]() { CloseConfirm(); });
	ConfirmBox->SetContent(Dialog);
	TopDefaultFocus = Dialog->GetDefaultFocus();
	ApplyInputMode(Dialog->GetDefaultFocus());
}

void FCenizaScreenHost::CloseConfirm()
{
	if (!bConfirmOpen)
	{
		return;
	}
	bConfirmOpen = false;
	ConfirmBox->SetContent(SNullWidget::NullWidget);
	ScreenBox->SetEnabled(true);
	SettingsBox->SetEnabled(true);
	TopDefaultFocus = FocusBeforeConfirm;
	ApplyInputMode(FocusBeforeConfirm.Pin());
}
