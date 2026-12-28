#include "CenizaScreenHost.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaColorVision.h"
#include "CenizaDisplaySettings.h"
#include "CenizaSettingsStorage.h"
#include "CenizaSettingsSubsystem.h"

#include "Front/SCenizaNoticePage.h"
#include "Kit/CenizaUiStack.h"
#include "Settings/SCenizaSettingsPage.h"

using namespace Ceniza;

/* The settings over the title or over the pause, the notice read again from them and the clearing of the saved data. */

void FCenizaScreenHost::OpenSettings()
{
	if (!Flow.OpenSettings())
	{
		return;
	}
	const FCenizaUiContext Context = MakeContext();
	const bool bCorrupt = Context.Settings && Context.Settings->WasSettingsFileCorrupt() && !bCorruptNoticeDone;
	const TSharedRef<SCenizaSettingsPage> Page = SNew(SCenizaSettingsPage, MakeKit())
													 .ShowCorrupt(bCorrupt)
													 // The data is only cleared from the title, with no game under the screen.
													 .CanClearData(Flow.Get() == EScreen::Start)
													 .OnBack(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::CloseSettings))
													 .OnClearData(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::AskClearData))
													 .OnReadNotice(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::ReadNoticeAgain))
													 .OnAsk(FCenizaQuestion::CreateSP(this, &FCenizaScreenHost::Ask));
	SettingsPage = Page;
	Stack->Push(Page, true);
}

void FCenizaScreenHost::CloseSettings()
{
	if (!Flow.IsSettingsOpen())
	{
		return;
	}
	Flow.Back();
	// The player has seen the settings: the damaged-file notice of the title menu is done.
	bCorruptNoticeDone = true;
	if (Flow.Get() == EScreen::Paused)
	{
		PauseFocus = ECenizaPauseItem::Settings;
	}
	// The screen underneath is built again: the text size or the saved data may have changed.
	Show();
}

void FCenizaScreenHost::ReadNoticeAgain()
{
	const TSharedPtr<SCenizaSettingsPage> Settings = SettingsPage.Pin();
	if (!Settings.IsValid() || Stack->GetTop() != Settings)
	{
		return;
	}
	const FSimpleDelegate Close = FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::CloseNotice);
	Stack->Push(SNew(SCenizaNoticePage, MakeKit()).OnAccepted(Close).OnBack(Close), true);
}

void FCenizaScreenHost::CloseNotice()
{
	const TSharedPtr<SCenizaSettingsPage> Settings = SettingsPage.Pin();
	if (!Settings.IsValid() || Stack->GetTop() == Settings)
	{
		return;
	}
	Stack->Pop();
	// What was chosen on the notice shows on its row, where the focus went back.
	Settings->Refresh();
}

void FCenizaScreenHost::AskClearData()
{
	const FCenizaUiContext Context = MakeContext();
	Ask(Context.T("Settings.ClearData"), Context.T("Settings.ClearConfirm"), Context.T("Settings.ClearYes"), Context.T("Settings.ClearNo"),
		true, [this]() { ClearData(); });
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
	bDataCleared = bCleared;
	bCorruptNoticeDone = true;
	MenuFocus = ECenizaMenuItem::Default;
	// As on the first start: the whole notice again.
	Flow.Begin(false);
	Show();
}
