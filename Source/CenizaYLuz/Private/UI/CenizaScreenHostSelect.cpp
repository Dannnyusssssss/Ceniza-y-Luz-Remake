#include "CenizaScreenHost.h"

#include "CenizaMenuStage.h"
#include "CenizaPlayerController.h"
#include "CenizaTextSubsystem.h"
#include "Engine/World.h"
#include "Front/SCenizaSelectPage.h"
#include "Kit/CenizaUiStack.h"
#include "Kit/SCenizaModal.h"

using namespace Ceniza;

/* The choice between the twins: its screen, the question before starting and the start of the game. */

TSharedRef<SCenizaPage> FCenizaScreenHost::MakeSelectPage()
{
	UWorld* World = Controller.GetWorld();
	const TSharedRef<SCenizaSelectPage> Page = SNew(SCenizaSelectPage, MakeKit())
												   .Stage(World ? ACenizaMenuStage::Find(*World) : nullptr)
												   .Player(&Controller)
												   .OnChosen(SCenizaSelectPage::FOnChosen::CreateSP(this, &FCenizaScreenHost::AskChoice))
												   .OnBack(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::LeaveSelect));
	SelectPage = Page;
	return Page;
}

void FCenizaScreenHost::AskChoice(int32 Twin)
{
	// One question at a time, and none once the choice is made.
	const TSharedPtr<SCenizaSelectPage> Page = SelectPage.Pin();
	if (!Page.IsValid() || Stack->GetTop() != Page || Page->IsLeaving())
	{
		return;
	}
	const FCenizaUiContext Context = MakeContext();
	const FString NameKey = FString::Printf(TEXT("Character.%s.Name"), *ACenizaMenuStage::GetTwinId(Twin).ToString());
	const FSimpleDelegate Close = FSimpleDelegate::CreateSPLambda(this, [this]() { Stack->Pop(); });
	TArray<FCenizaModalChoice> Choices;
	Choices.Add({Context.T("Menu.Start"), false, FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::AcceptChoice, Twin)});
	Choices.Add({Context.T("Select.Back"), false, Close});
	// The arena keeps nothing: there the choice can be changed.
	Stack->Push(SNew(SCenizaModal, MakeKit())
			.Title(FText::Format(Context.T("Select.ConfirmTitle"), Context.T(*NameKey)))
			.Message(bArenaIntent ? FText::GetEmpty() : Context.T("Select.ConfirmWarning"))
			.Choices(Choices)
			// Starting has the focus: going back loses nothing.
			.InitialChoice(0)
			.ConfirmHint(Context.T("ActionBar.Confirm"))
			.BackHint(Context.T("Select.Back"))
			.OnBack(Close));
}

void FCenizaScreenHost::AcceptChoice(int32 Twin)
{
	const TSharedPtr<SCenizaSelectPage> Page = SelectPage.Pin();
	if (Flow.Get() != EScreen::Select || !Page.IsValid() || Page->IsLeaving())
	{
		return;
	}
	// Closing the question destroys the delegate that called this: nothing of it is used after.
	Stack->Pop();

	UWorld* World = Controller.GetWorld();
	ACenizaMenuStage* Stage = World ? ACenizaMenuStage::Find(*World) : nullptr;
	FSelectScene* Selection = Stage ? Stage->GetSelection() : nullptr;
	if (!Selection)
	{
		StartChosen(Twin);
		return;
	}
	Selection->Focus(Twin);
	Stage->OnSelectionDone = FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::StartChosen, Twin);
	Page->Leave();
}

void FCenizaScreenHost::StartChosen(int32 Twin)
{
	if (Flow.Get() != EScreen::Select)
	{
		return;
	}
	Flow.Advance();
	const FName CharacterId = ACenizaMenuStage::GetTwinId(Twin);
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
}

void FCenizaScreenHost::LeaveSelect()
{
	if (Flow.Back())
	{
		Show();
	}
}
