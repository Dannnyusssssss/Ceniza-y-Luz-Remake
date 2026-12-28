#include "CenizaScreenHost.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaDisplaySettings.h"
#include "CenizaPlayerController.h"
#include "CenizaSettingsChoices.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTextSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "SCenizaScreen.h"
#include "Front/SCenizaBootFade.h"
#include "Kit/CenizaUiInputReader.h"
#include "Kit/CenizaUiStack.h"
#include "Kit/SCenizaPage.h"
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

	// Two layers: the older screens, enlarged whole by the text size, and the stack of the kit, which is not.
	Stack = MakeShared<FCenizaUiStack>();
	SAssignNew(Root, SOverlay) +
		SOverlay::Slot()[SNew(SDPIScaler)
				.DPIScale_Lambda([this]() { return TextScale; })[SNew(SOverlay) + SOverlay::Slot()[SAssignNew(ScreenBox, SBox)] +
																 SOverlay::Slot()[SAssignNew(SettingsBox, SBox)] +
																 SOverlay::Slot()[SAssignNew(ConfirmBox, SBox)]]] +
		SOverlay::Slot()[Stack->MakeWidget()] + SOverlay::Slot()[SAssignNew(BootFade, SCenizaBootFade)];
	Root->SetVisibility(EVisibility::Collapsed);
	GEngine->GameViewport->AddViewportWidgetContent(Root.ToSharedRef(), ScreensZOrder);

	const FCenizaUiContext Context = MakeContext();
	Input = MakeShared<FCenizaUiInputReader>(Device, Stack.ToSharedRef(), Context.Texts, Context.Settings);
	Input->OnKeyDown = [this](const FKeyEvent& Event) { return !Event.IsRepeat() && HandlePauseKeyInMenu(Event.GetKey()); };
	FSlateApplication::Get().RegisterInputPreProcessor(Input);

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
	// The menus' frame limit leaves with them: the next level sets its own.
	CenizaDisplay::SetMenuFrameLimit(false);
	BootFade.Reset();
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

void FCenizaScreenHost::RefreshTextScale()
{
	const FCenizaUiContext Context = MakeContext();
	const ETextSize Size = Context.Settings ? Context.Settings->GetSettings().TextSize : ETextSize::Normal;
	TextScale = static_cast<float>(GetTextScale(Size));
}

void FCenizaScreenHost::Show()
{
	if (!bInstalled)
	{
		return;
	}
	const FCenizaUiContext Context = MakeContext();
	const FCenizaScreenActions Actions = MakeActions();

	// A screen of the older layer replaces whatever the kit's stack had.
	Stack->Clear();
	ConfirmBox->SetContent(SNullWidget::NullWidget);
	SettingsBox->SetContent(SNullWidget::NullWidget);
	ScreenBox->SetEnabled(true);
	ScreenBox->SetVisibility(EVisibility::SelfHitTestInvisible);
	bConfirmOpen = false;
	UpdateScene();

	TSharedPtr<SCenizaScreen> Screen;
	switch (Flow.Get())
	{
		case EScreen::Notice:
		case EScreen::Start:
		case EScreen::Select:
			ShowFront();
			return;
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

void FCenizaScreenHost::RefocusMenu()
{
	if (!bInstalled || !Flow.IsMenuUp() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	if (const TSharedPtr<SCenizaPage> Page = Stack->GetTop())
	{
		Page->EnsureFocus();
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
