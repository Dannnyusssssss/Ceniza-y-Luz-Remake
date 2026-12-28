#include "CenizaScreenHost.h"

#include "CenizaSettingsSubsystem.h"
#include "Framework/Application/SlateApplication.h"
#include "Kit/CenizaUiStack.h"
#include "Kit/SCenizaPage.h"
#include "SCenizaScreen.h"
#include "SCenizaSettingsScreen.h"
#include "Widgets/Layout/SBox.h"

using namespace Ceniza;

/*
 * The two things that open over a screen of the host: the settings and a yes/no question. Each gives the focus back to what
 * opened it.
 */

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
	if (const TSharedPtr<SCenizaPage> Page = Stack->GetTop())
	{
		Page->ReleaseConfirm();
	}
	Stack->SetShown(false);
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

	// The player has seen the settings: the damaged-file notice of the title menu is done.
	bCorruptNoticeDone = true;
	if (Flow.Get() == EScreen::Start)
	{
		// The menu is built again: the text size or the saved data may have changed.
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
