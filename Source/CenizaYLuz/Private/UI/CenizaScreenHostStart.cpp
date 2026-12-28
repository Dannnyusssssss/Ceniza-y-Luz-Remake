#include "CenizaScreenHost.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaDisplaySettings.h"
#include "CenizaMenu.h"
#include "CenizaMenuStage.h"
#include "CenizaPlayerController.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTextSubsystem.h"
#include "CenizaTravelSubsystem.h"
#include "Engine/World.h"
#include "Front/SCenizaBootFade.h"
#include "Front/SCenizaCreditsPage.h"
#include "Front/SCenizaNoticePage.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GeneralProjectSettings.h"
#include "Kit/CenizaUiStack.h"
#include "Misc/PackageName.h"

using namespace Ceniza;

/* The front of the game: the notice, the title menu with its questions and the credits, and the scene behind them. */

void FCenizaScreenHost::UpdateScene()
{
	CenizaDisplay::SetMenuFrameLimit(Flow.IsMenuUp());

	const EScreen Screen = Flow.Get();
	const bool bFront = Screen == EScreen::Notice || Screen == EScreen::Start || Screen == EScreen::Select;
	UWorld* World = Controller.GetWorld();
	// The scene only exists while nobody is playing.
	if (!bFront || !World || Controller.GetPawn())
	{
		return;
	}
	bool bNew = false;
	if (ACenizaMenuStage* Stage = ACenizaMenuStage::Open(*World, bNew))
	{
		Stage->ViewFrom(Controller);
		if (Screen == EScreen::Select)
		{
			const FCenizaUiContext Context = MakeContext();
			Stage->BeginSelection(Context.Settings ? Context.Settings->GetSettings().TextSize : ETextSize::Normal);
		}
		else
		{
			Stage->EndSelection();
			// Calm while the notice is up.
			Stage->SetDriftAllowed(Screen != EScreen::Notice);
		}
		// Arriving by a journey, its own ink opens on the scene.
		if (bNew && BootFade.IsValid() && !IsIntroPlaying() && !UCenizaTravelSubsystem::HoldsWorld(World))
		{
			BootFade->Play();
		}
	}
}

void FCenizaScreenHost::ShowFront()
{
	EnterMenuInput();

	if (Flow.Get() == EScreen::Notice)
	{
		Stack->Push(MakeNotice());
		return;
	}
	if (Flow.Get() == EScreen::Select)
	{
		Stack->Push(MakeSelectPage());
		return;
	}
	const TSharedRef<SCenizaMenuPage> Menu = SNew(SCenizaMenuPage, MakeKit())
												 .View(MakeMenuView())
												 .OnChosen(SCenizaMenuPage::FOnChosen::CreateSP(this, &FCenizaScreenHost::ChooseInMenu));
	MenuPage = Menu;
	Stack->Push(Menu);
}

TSharedRef<SCenizaPage> FCenizaScreenHost::MakeNotice()
{
	return SNew(SCenizaNoticePage, MakeKit()).OnAccepted(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::AcceptNotice));
}

void FCenizaScreenHost::AcceptNotice()
{
	if (Flow.Get() != EScreen::Notice)
	{
		return;
	}
	const FCenizaUiContext Context = MakeContext();
	if (Context.Settings)
	{
		FSettings Settings = Context.Settings->GetSettings();
		Settings.bNoticeSeen = true;
		Context.Settings->SetSettings(Settings);
	}
	Flow.Advance();
	Show();
}

FCenizaMenuView FCenizaScreenHost::MakeMenuView() const
{
	const FCenizaUiContext Context = MakeContext();
	FCenizaMenuView View;
	View.Initial = MenuFocus;
	// The number alone: it needs no words.
	View.Version = FText::FromString(GetDefault<UGeneralProjectSettings>()->ProjectVersion);

	if (Context.Settings && Context.Settings->WasSettingsFileCorrupt() && !bCorruptNoticeDone)
	{
		View.Notices.Add(Context.T("Settings.Corrupt"));
	}
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	if (Catalog)
	{
		const FCenizaSaveLoadResult Save = Adventure->ReadSave();
		const FSaveSummary Summary = SummarizeSave(Save.bFileExisted, Save.Parse, *Catalog,
			[](FName Zone) { return FPackageName::DoesPackageExist(UCenizaAdventureSubsystem::MapPathForZone(Zone)); });
		View.Save = Summary.State;
		View.Summary = DescribeSave(Summary, Adventure->GetSavePath());
		if (Save.NeedsWarning() && !Save.Parse.bWasCorrupt)
		{
			View.Notices.Add(Context.T("Save.Repaired"));
		}
	}
	if (bDataCleared)
	{
		View.Notices.Add(Context.T("Settings.Cleared"));
	}
	return View;
}

TArray<FText> FCenizaScreenHost::DescribeSave(const FSaveSummary& Summary, const FString& SavePath) const
{
	const FCenizaUiContext Context = MakeContext();
	TArray<FText> Lines;
	if (Summary.State == ESaveState::Unreadable)
	{
		Lines.Add(Context.T("Menu.Save.Unreadable"));
	}
	if (Summary.State != ESaveState::Ready)
	{
		return Lines;
	}

	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	const FZoneDef* Zone = Catalog ? Catalog->FindZone(Summary.Zone) : nullptr;
	const FString CharacterKey = FString::Printf(TEXT("Character.%s.Name"), *Summary.Character.ToString());
	const FText Character = Context.T(*CharacterKey);
	const FText Place = Zone && Context.Texts ? Context.Texts->Get(Zone->NameKey) : FText::FromName(Summary.Zone);
	const FText Both = Context.T("Menu.Save.Place");

	Lines.Add(FText::Format(Both, Place, Character));
	Lines.Add(FText::Format(Both, FText::Format(Context.T("Menu.Save.Hearts"), Context.Number(Summary.Hearts)),
		FText::Format(Context.T("Inventory.Sparks"), Context.Number(Summary.Sparks))));
	const FText Date = Context.SaveDate(SavePath);
	if (!Date.IsEmpty())
	{
		Lines.Add(Date);
	}
	return Lines;
}

void FCenizaScreenHost::ChooseInMenu(ECenizaMenuItem Item)
{
	if (Flow.Get() != EScreen::Start || Flow.IsSettingsOpen())
	{
		return;
	}
	MenuFocus = Item;
	switch (Item)
	{
		case ECenizaMenuItem::Continue:
			ContinueSaved();
			break;
		case ECenizaMenuItem::NewGame:
			AskNewGame();
			break;
		case ECenizaMenuItem::Arena:
			ChooseCharacter(true);
			break;
		case ECenizaMenuItem::Settings:
			OpenSettings();
			break;
		case ECenizaMenuItem::Credits:
			ShowCredits();
			break;
		case ECenizaMenuItem::Quit:
			AskQuit();
			break;
		case ECenizaMenuItem::Default:
			break;
	}
}

void FCenizaScreenHost::ContinueSaved()
{
	if (!Controller.ContinueAdventure())
	{
		// The file stopped being usable since the menu was drawn: draw it again, with the reason.
		Show();
	}
}

void FCenizaScreenHost::AskNewGame()
{
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	// A file that cannot be read is replaced too, so it asks as well.
	if (Adventure && Adventure->ReadSave().bFileExisted)
	{
		AskOnMenu(TEXT("Menu.NewGame"), TEXT("Menu.NewGameConfirm"), TEXT("Menu.NewGameYes"), TEXT("Menu.NewGameNo"), true,
			[this]() { ChooseCharacter(false); });
		return;
	}
	ChooseCharacter(false);
}

void FCenizaScreenHost::AskQuit()
{
	AskOnMenu(
		TEXT("Menu.Quit"), TEXT("Menu.QuitConfirm"), TEXT("Menu.QuitYes"), TEXT("Menu.QuitNo"), false, [this]() { Controller.QuitGame(); });
}

void FCenizaScreenHost::AskOnMenu(
	const TCHAR* TitleKey, const TCHAR* MessageKey, const TCHAR* YesKey, const TCHAR* NoKey, bool bDangerous, TFunction<void()> OnYes)
{
	if (Stack->GetTop() != MenuPage.Pin())
	{
		return;
	}
	const FCenizaUiContext Context = MakeContext();
	Ask(Context.T(TitleKey), Context.T(MessageKey), Context.T(YesKey), Context.T(NoKey), bDangerous, MoveTemp(OnYes));
}

void FCenizaScreenHost::ShowCredits()
{
	if (Stack->GetTop() != MenuPage.Pin())
	{
		return;
	}
	Stack->Push(SNew(SCenizaCreditsPage, MakeKit()).OnBack(FSimpleDelegate::CreateSPLambda(this, [this]() { Stack->Pop(); })), true);
}

void FCenizaScreenHost::ChooseCharacter(bool bForArena)
{
	bArenaIntent = bForArena;
	if (!bForArena)
	{
		bDataCleared = false;
	}
	Flow.Advance();
	Show();
}
