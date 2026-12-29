#include "CenizaScreenHost.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaPlayerController.h"
#include "CenizaTextSubsystem.h"
#include "Engine/World.h"

#include "Kit/CenizaUiStack.h"
#include "Pause/SCenizaControlsPage.h"
#include "Pause/SCenizaDeathPage.h"

using namespace Ceniza;

/* The pause, what opens from it (the controls, the inventory, leaving the game) and the defeat. */

void FCenizaScreenHost::ShowPauseMenu()
{
	EnterMenuInput();
	const TSharedRef<SCenizaPausePage> Page = SNew(SCenizaPausePage, MakeKit())
												  .View(MakePauseView())
												  .OnChosen(SCenizaPausePage::FOnChosen::CreateSP(this, &FCenizaScreenHost::ChooseInPause));
	PausePage = Page;
	Stack->Push(Page);
}

FCenizaPauseView FCenizaScreenHost::MakePauseView() const
{
	const FCenizaUiContext Context = MakeContext();
	FCenizaPauseView View;
	View.Initial = PauseFocus;
	const FString CharacterKey = FString::Printf(TEXT("Character.%s.Name"), *Controller.GetChosenCharacter().ToString());
	View.Character = Context.T(*CharacterKey);
	switch (PauseReason)
	{
		case EPauseReason::FocusLost:
			View.Reason = Context.T("Pause.FocusLost");
			break;
		case EPauseReason::GamepadLost:
			View.Reason = Context.T("Pause.GamepadLost");
			break;
		case EPauseReason::Player:
			break;
	}

	const UCenizaZoneSubsystem* Zone = GetZone();
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	if (!Zone || !Catalog || !Context.Texts)
	{
		View.Zone = Context.T("Zone.Arena.Name");
		return View;
	}
	View.bAdventure = true;
	// Over a conversation or the shop there is no opening the inventory: that screen is still there.
	View.bInventory = PanelView == EPanelView::None;
	View.Sparks = Zone->GetSparks();
	if (const FZoneDef* Place = Catalog->FindZone(Adventure->GetProgress().Place.Zone))
	{
		View.Zone = Context.Texts->Get(Place->NameKey);
	}
	const FName Objective = Zone->GetObjectiveKey();
	if (!Objective.IsNone())
	{
		View.Objective = Context.Texts->GetWithKeys(Objective);
	}
	return View;
}

void FCenizaScreenHost::ChooseInPause(ECenizaPauseItem Item)
{
	if (Flow.Get() != EScreen::Paused || Flow.IsSettingsOpen() || Stack->GetTop() != PausePage.Pin())
	{
		return;
	}
	PauseFocus = Item;
	switch (Item)
	{
		case ECenizaPauseItem::Resume:
			Controller.ResumeGame();
			break;
		case ECenizaPauseItem::Inventory:
			OpenInventoryFromPause();
			break;
		case ECenizaPauseItem::Controls:
			ShowControls();
			break;
		case ECenizaPauseItem::Settings:
			OpenSettings();
			break;
		case ECenizaPauseItem::ToStart:
			AskToStart(TEXT("Pause.ToStart"));
			break;
	}
}

void FCenizaScreenHost::ShowControls()
{
	Stack->Push(SNew(SCenizaControlsPage, MakeKit()).OnBack(FSimpleDelegate::CreateSPLambda(this, [this]() { Stack->Pop(); })), true);
}

void FCenizaScreenHost::OpenInventoryFromPause()
{
	if (!GetZone() || PanelView != EPanelView::None || !Flow.OpenPanelFromPause())
	{
		return;
	}
	PanelView = EPanelView::Inventory;
	PanelFeedback = FText::GetEmpty();
	BagTab = 0;
	BagFocus = INDEX_NONE;
	// The second click of a double click on the row must not drink.
	DealGuard.Arm(GetUiTime());
	Controller.OnPanelChanged();
	Show();
}

void FCenizaScreenHost::ShowDeathMenu()
{
	EnterMenuInput();
	DeathGuard.Arm(GetUiTime(), UiDeathConfirmDelay);
	const UWorld* World = Controller.GetWorld();
	const UCenizaArenaSubsystem* Arena = World ? World->GetSubsystem<UCenizaArenaSubsystem>() : nullptr;
	Stack->Push(SNew(SCenizaDeathPage, MakeKit())
			.Arena(Arena && Arena->IsWaveMode())
			.OnRetry(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::ChooseAfterDeath, true))
			.OnToStart(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::ChooseAfterDeath, false)));
}

void FCenizaScreenHost::ChooseAfterDeath(bool bRetry)
{
	if (Flow.Get() != EScreen::Dead || !DeathGuard.IsReady(GetUiTime()))
	{
		return;
	}
	if (bRetry)
	{
		Controller.RetryAfterDeath();
	}
	else
	{
		AskToStart(TEXT("Death.ToStart"));
	}
}

void FCenizaScreenHost::AskToStart(const TCHAR* TitleKey)
{
	const FCenizaUiContext Context = MakeContext();
	// The arena saves nothing; in the adventure, when it was saved last says what is at stake.
	FText Message = Context.T("Pause.ToStartArena");
	if (GetZone())
	{
		UCenizaAdventureSubsystem* Adventure = GetAdventure();
		const FText Saved = Adventure ? Context.SaveDate(Adventure->GetSavePath()) : FText::GetEmpty();
		Message = Saved.IsEmpty() ? Context.T("Pause.ToStartConfirm") : FText::Format(Context.T("Pause.ToStartLoss"), Saved);
	}
	Ask(Context.T(TitleKey), Message, Context.T("Pause.ToStartYes"), Context.T("Pause.ToStartNo"), true,
		[this]() { Controller.ReturnToStart(); });
}
