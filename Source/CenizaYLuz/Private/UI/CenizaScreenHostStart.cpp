#include "CenizaScreenHost.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaColorVision.h"
#include "CenizaDisplaySettings.h"
#include "CenizaMenu.h"
#include "CenizaMenuStage.h"
#include "CenizaPlayerController.h"
#include "CenizaSettingsStorage.h"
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
#include "HAL/FileManager.h"
#include "Kit/CenizaUiStack.h"
#include "Kit/SCenizaModal.h"
#include "Misc/PackageName.h"
#include "Widgets/Layout/SBox.h"

using namespace Ceniza;

/* The front of the game: the notice, the title menu with its questions and the credits, and the scene behind them. */

namespace
{
	/** The line that says when the game was saved; empty if the date of the file makes no sense. */
	FText DescribeDate(const FCenizaUiContext& Context, const FString& SavePath)
	{
		const FDateTime Utc = IFileManager::Get().GetTimeStamp(*SavePath);
		const FDateTime Now = FDateTime::Now();
		// The file system answers in universal time; the player reads the clock on the wall.
		const FTimespan Offset = FTimespan::FromMinutes(FMath::RoundToDouble((Now - FDateTime::UtcNow()).GetTotalMinutes()));
		// A file that cannot be asked gives the first date there is: nothing can be taken from it.
		const bool bKnown = Utc > FDateTime::MinValue() + FTimespan::FromDays(1);
		const FSaveDate Date = DescribeSaveDate(bKnown ? Utc + Offset : Utc, Now);
		if (Date.Day == ESaveDay::Hidden)
		{
			return FText::GetEmpty();
		}

		FText When;
		if (Date.Day == ESaveDay::Other)
		{
			const FString MonthKey = FString::Printf(TEXT("Date.Month.%02d"), Date.Month);
			When = FText::Format(Context.T("Date.DayMonth"), FText::AsNumber(Date.DayOfMonth), Context.T(*MonthKey));
			if (!Date.bThisYear)
			{
				When = FText::Format(
					Context.T("Date.DayMonth"), When, FText::AsNumber(Date.Year, &FNumberFormattingOptions::DefaultNoGrouping()));
			}
		}
		else
		{
			const FText Time = FText::FromString(FString::Printf(TEXT("%d:%02d"), Date.Hour, Date.Minute));
			When = FText::Format(Context.T(Date.Day == ESaveDay::Today ? TEXT("Date.Today") : TEXT("Date.Yesterday")), Time);
		}
		return FText::Format(Context.T("Menu.Save.Date"), When);
	}
} // namespace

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
		if (bNew && BootFade.IsValid() && !UCenizaTravelSubsystem::HoldsWorld(World))
		{
			BootFade->Play();
		}
	}
}

void FCenizaScreenHost::ShowFront()
{
	ScreenBox->SetContent(SNullWidget::NullWidget);
	CurrentScreen.Reset();
	TopDefaultFocus.Reset();
	Root->SetVisibility(EVisibility::SelfHitTestInvisible);

	// The mode goes first: the screen then takes the focus.
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Controller.SetInputMode(Mode);
	Controller.SetShowMouseCursor(true);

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
	const FCenizaUiContext Context = MakeContext();
	if (Context.Settings && Context.Settings->GetSettings().bNoticeSeen)
	{
		return SNew(SCenizaBriefNoticePage, MakeKit()).OnDone(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::AcceptNotice, false));
	}
	return SNew(SCenizaNoticePage, MakeKit())
		.OnAccepted(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::AcceptNotice, true))
		.OnSettingsChanged(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::RefreshTextScale));
}

void FCenizaScreenHost::AcceptNotice(bool bFull)
{
	if (Flow.Get() != EScreen::Notice)
	{
		return;
	}
	const FCenizaUiContext Context = MakeContext();
	if (bFull && Context.Settings)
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
	Lines.Add(FText::Format(
		Both, FText::Format(Context.T("Menu.Save.Hearts"), Summary.Hearts), FText::Format(Context.T("Inventory.Sparks"), Summary.Sparks)));
	const FText Date = DescribeDate(Context, SavePath);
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
		Ask(TEXT("Menu.NewGame"), TEXT("Menu.NewGameConfirm"), TEXT("Menu.NewGameYes"), TEXT("Menu.NewGameNo"), true,
			[this]() { ChooseCharacter(false); });
		return;
	}
	ChooseCharacter(false);
}

void FCenizaScreenHost::AskQuit()
{
	Ask(TEXT("Menu.Quit"), TEXT("Menu.QuitConfirm"), TEXT("Menu.QuitYes"), TEXT("Menu.QuitNo"), false, [this]() { Controller.QuitGame(); });
}

void FCenizaScreenHost::Ask(
	const TCHAR* TitleKey, const TCHAR* MessageKey, const TCHAR* YesKey, const TCHAR* NoKey, bool bDangerous, TFunction<void()> OnYes)
{
	// One question at a time.
	if (Stack->GetTop() != MenuPage.Pin())
	{
		return;
	}
	const FCenizaUiContext Context = MakeContext();
	const FSimpleDelegate Close = FSimpleDelegate::CreateSPLambda(this, [this]() { Stack->Pop(); });
	TArray<FCenizaModalChoice> Choices;
	Choices.Add({Context.T(NoKey), false, Close});
	Choices.Add({Context.T(YesKey), bDangerous,
		FSimpleDelegate::CreateSPLambda(this,
			[this, OnYes]()
			{
				// Closing the question may destroy this delegate and what it holds.
				const TFunction<void()> Do = OnYes;
				Stack->Pop();
				Do();
			})});
	Stack->Push(SNew(SCenizaModal, MakeKit())
			.Title(Context.T(TitleKey))
			.Message(Context.T(MessageKey))
			.Choices(Choices)
			.InitialChoice(0)
			.ConfirmHint(Context.T("ActionBar.Confirm"))
			.BackHint(Context.T("Select.Back"))
			.OnBack(Close));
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
	bDataCleared = bCleared;
	bCorruptNoticeDone = true;
	MenuFocus = ECenizaMenuItem::Default;
	// As on the first start: the whole notice again.
	Flow.Begin(false);
	Show();
}
