#include "CenizaScreenHost.h"

#include "CenizaPlayerController.h"

using namespace Ceniza;

/* What the screens of the older layer (pause, death and the settings) ask the host to do. */

FCenizaScreenActions FCenizaScreenHost::MakeActions()
{
	FCenizaScreenActions Actions;
	if (Flow.Get() == EScreen::Start)
	{
		Actions.ClearData = [this]()
		{
			const FCenizaUiContext Context = MakeContext();
			ShowConfirm(Context.T("Settings.ClearConfirm"), Context.T("Settings.ClearYes"), Context.T("Settings.ClearNo"),
				[this]() { ClearData(); });
		};
	}
	Actions.RetryPressed = [this]() { Controller.RetryAfterDeath(); };
	Actions.OpenSettings = [this]() { OpenSettings(); };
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
