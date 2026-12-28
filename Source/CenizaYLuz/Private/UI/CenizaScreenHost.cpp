#include "CenizaScreenHost.h"

#include "CenizaDisplaySettings.h"
#include "CenizaPlayerController.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTextSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Front/SCenizaBootFade.h"
#include "Front/SCenizaBootIntro.h"
#include "Front/SCenizaReminder.h"
#include "Kit/CenizaUiInputReader.h"
#include "Kit/CenizaUiStack.h"
#include "Kit/SCenizaModal.h"
#include "Kit/SCenizaPage.h"
#include "Settings/SCenizaSettingsPage.h"
#include "Widgets/SOverlay.h"

using namespace Ceniza;

DEFINE_LOG_CATEGORY_STATIC(LogCenizaScreens, Log, All);

namespace
{
	/** Draw order of the screens in the game window (above the game, below the debug overlay). */
	constexpr int32 ScreensZOrder = 10;
} // namespace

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

	Stack = MakeShared<FCenizaUiStack>();
	SAssignNew(Root, SOverlay) + SOverlay::Slot()[Stack->MakeWidget()] + SOverlay::Slot()[SAssignNew(BootFade, SCenizaBootFade)] +
		SOverlay::Slot()[SAssignNew(Reminder, SCenizaReminder)
				.InView_Lambda(
					[this]() { return Flow.Get() == EScreen::Start && !Flow.IsSettingsOpen() && Stack->GetTop() == MenuPage.Pin(); })] +
		SOverlay::Slot()[SAssignNew(BootIntro, SCenizaBootIntro)];
	Root->SetVisibility(EVisibility::Collapsed);
	GEngine->GameViewport->AddViewportWidgetContent(Root.ToSharedRef(), ScreensZOrder);

	const FCenizaUiContext Context = MakeContext();
	Input = MakeShared<FCenizaUiInputReader>(Device, Stack.ToSharedRef(), Context.Texts, Context.Settings);
	Input->OnKeyDown = [this](const FKeyEvent& Event) { return !Event.IsRepeat() && HandlePauseKeyInMenu(Event.GetKey()); };
	// While the opening is up every press is its own: it skips, and reaches nothing behind.
	Input->Gate = [this](bool bPress)
	{
		if (!IsIntroPlaying())
		{
			return false;
		}
		if (bPress)
		{
			BootIntro->Skip();
		}
		return true;
	};
	FSlateApplication::Get().RegisterInputPreProcessor(Input);

	bInstalled = true;
	return true;
}

void FCenizaScreenHost::Remove()
{
	if (!bInstalled)
	{
		return;
	}
	bInstalled = false;
	// The menus' frame limit leaves with them: the next level sets its own.
	CenizaDisplay::SetMenuFrameLimit(false);
	BootFade.Reset();
	BootIntro.Reset();
	Reminder.Reset();
	if (Input.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(Input);
	}
	Input.Reset();
	if (Stack.IsValid())
	{
		Stack->Clear();
	}
	Stack.Reset();
	if (Root.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Root.ToSharedRef());
	}
	Root.Reset();
}

void FCenizaScreenHost::Begin(bool bSkipMenus, bool bBootIntro)
{
	const FCenizaUiContext Context = MakeContext();
	const bool bNoticeSeen = Context.Settings && Context.Settings->GetSettings().bNoticeSeen;
	Flow.Begin(bSkipMenus, bNoticeSeen);
	bReminderDue = !bSkipMenus && bNoticeSeen;
	// Before the screens: the scene behind must know that the opening covers it.
	if (bBootIntro && !bSkipMenus && bInstalled)
	{
		PlayIntro();
	}
	Show();
	if (!IsIntroPlaying())
	{
		ShowReminderIfDue();
	}
}

void FCenizaScreenHost::PlayIntro()
{
	const FCenizaUiContext Context = MakeContext();
	FBootIntroOptions Options;
	Options.bReduceMotion = Context.Settings && Context.Settings->IsReduceMotion();
	Options.bReduceFlashing = Context.Settings && Context.Settings->IsReduceFlashing();
	BootIntro->Play(Options, FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::ShowReminderIfDue));
}

bool FCenizaScreenHost::IsIntroPlaying() const
{
	return BootIntro.IsValid() && BootIntro->IsPlaying();
}

void FCenizaScreenHost::ShowReminderIfDue()
{
	if (!bReminderDue || Flow.Get() != EScreen::Start || !Reminder.IsValid())
	{
		return;
	}
	bReminderDue = false;
	const FCenizaUiContext Context = MakeContext();
	Reminder->Show(MakeKit(), Context.T("Notice.Short"));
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

bool FCenizaScreenHost::IsKitScreenUp() const
{
	return Stack.IsValid() && !Stack->IsEmpty();
}

FCenizaKit FCenizaScreenHost::MakeKit() const
{
	const FCenizaUiContext Context = MakeContext();
	FCenizaKit Kit;
	Kit.Texts = Context.Texts;
	Kit.Settings = Context.Settings;
	Kit.Device = Device;
	if (Context.Settings)
	{
		Kit.TextSize = Context.Settings->GetSettings().TextSize;
		Kit.bReduceMotion = Context.Settings->IsReduceMotion();
	}
	return Kit;
}

void FCenizaScreenHost::Show()
{
	if (!bInstalled)
	{
		return;
	}
	Stack->Clear();
	UpdateScene();

	switch (Flow.Get())
	{
		case EScreen::Notice:
		case EScreen::Start:
		case EScreen::Select:
			ShowFront();
			return;
		case EScreen::Paused:
			ShowPauseMenu();
			return;
		case EScreen::Dead:
			ShowDeathMenu();
			return;
		case EScreen::Panel:
			ShowPanel();
			return;
		case EScreen::Playing:
			LeaveMenuInput();
			return;
	}
}

void FCenizaScreenHost::EnterMenuInput()
{
	Root->SetVisibility(EVisibility::SelfHitTestInvisible);
	// Set before the screen is pushed: the screen then takes the focus.
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Controller.SetInputMode(Mode);
	Controller.SetShowMouseCursor(true);
}

void FCenizaScreenHost::LeaveMenuInput()
{
	// Back in the game: the game owns the input and the cursor is hidden.
	Root->SetVisibility(EVisibility::Collapsed);
	Controller.SetInputMode(FInputModeGameOnly());
	Controller.SetShowMouseCursor(false);
}

void FCenizaScreenHost::ShowPause(EPauseReason Reason)
{
	PauseReason = Reason;
	if (Flow.Pause())
	{
		PauseFocus = ECenizaPauseItem::Resume;
		Show();
	}
	else if (Flow.Get() == EScreen::Paused)
	{
		RefocusMenu();
	}
}

void FCenizaScreenHost::HidePause()
{
	if (Flow.IsPanelFromPause() && Flow.ClosePanel())
	{
		PanelView = EPanelView::None;
	}
	// Back closes the settings first and then the pause menu itself.
	for (int32 Guard = 0; Guard < 2 && Flow.Get() == EScreen::Paused; ++Guard)
	{
		Flow.Back();
	}
	Show();
}

void FCenizaScreenHost::RefocusMenu()
{
	if (!bInstalled || !IsMenuUp() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	if (const TSharedPtr<SCenizaPage> Page = Stack->GetTop())
	{
		Page->EnsureFocus();
	}
}

void FCenizaScreenHost::Ask(
	const FText& Title, const FText& Message, const FText& Yes, const FText& No, bool bDangerous, TFunction<void()> OnYes)
{
	// One question at a time.
	const TSharedPtr<SCenizaPage> Open = Question.Pin();
	if (Open.IsValid() && Stack->GetTop() == Open)
	{
		return;
	}
	const FCenizaUiContext Context = MakeContext();
	const FSimpleDelegate Close = FSimpleDelegate::CreateSPLambda(this, [this]() { Stack->Pop(); });
	TArray<FCenizaModalChoice> Choices;
	Choices.Add({No, false, Close});
	Choices.Add({Yes, bDangerous,
		FSimpleDelegate::CreateSPLambda(this,
			[this, OnYes]()
			{
				// Closing the question may destroy this delegate and what it holds.
				const TFunction<void()> Do = OnYes;
				Stack->Pop();
				Do();
			})});
	const TSharedRef<SCenizaModal> Modal = SNew(SCenizaModal, MakeKit())
											   .Title(Title)
											   .Message(Message)
											   .Choices(Choices)
											   .InitialChoice(0)
											   .ConfirmHint(Context.T("ActionBar.Confirm"))
											   .BackHint(Context.T("Select.Back"))
											   .OnBack(Close);
	Question = Modal;
	Stack->Push(Modal);
}

bool FCenizaScreenHost::HandlePauseKeyInMenu(const FKey& Key)
{
	const EScreen Screen = Flow.Get();
	// In a panel of the adventure Escape and the gamepad's B close it; the other pause keys open the pause menu over it.
	const bool bPanel = Screen == EScreen::Panel;
	if ((Screen != EScreen::Paused && !bPanel) || (bPanel && (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)))
	{
		return false;
	}
	const TSharedPtr<SCenizaSettingsPage> Settings = SettingsPage.Pin();
	const FCenizaUiContext Context = MakeContext();
	// A control waiting for its key takes this one too.
	if (!Context.Settings || (Settings.IsValid() && Settings->IsCapturing()))
	{
		return false;
	}
	const FString Name = Key.GetFName().ToString();
	const FInputBindings& Bindings = Context.Settings->GetSettings().Bindings;
	for (const FString& Slot : Bindings.Get(EGameAction::Pause).Slots)
	{
		if (Slot.IsEmpty() || Slot != Name)
		{
			continue;
		}
		if (bPanel)
		{
			// The inventory opened from the pause is one step into it; any other panel gets the pause over it.
			if (Flow.IsPanelFromPause())
			{
				ClosePanel();
			}
			else
			{
				Controller.PauseFromPanel();
			}
			return true;
		}
		const TSharedPtr<SCenizaPage> Top = Stack->GetTop();
		if (!Top.IsValid() || Top == PausePage.Pin())
		{
			Controller.ResumeGame();
			return true;
		}
		// Deeper in, it steps back one level; a key that also moves through the menus keeps doing that.
		const EUiCommand Command = GetUiCommand(Name, Bindings, false);
		if (Command != EUiCommand::None && Command != EUiCommand::Back)
		{
			return false;
		}
		Top->Handle(EUiCommand::Back);
		return true;
	}
	return false;
}
