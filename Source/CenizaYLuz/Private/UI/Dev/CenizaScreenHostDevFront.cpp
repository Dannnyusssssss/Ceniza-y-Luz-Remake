#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Algo/AnyOf.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaMenuStage.h"
#include "CenizaPlayerController.h"
#include "CenizaProgress.h"
#include "CenizaSaveStorage.h"
#include "CenizaSettingsSubsystem.h"

#include "../CenizaScreenHost.h"
#include "../Front/SCenizaBootIntro.h"
#include "../Front/SCenizaReminder.h"
#include "../Front/SCenizaSelectPage.h"
#include "../Kit/CenizaUiStack.h"

/*
 * Development only: the front screens with made-up data, for the capture script.
 *   Ceniza.Front <Notice|Brief|Menu|MenuNoSave|MenuBad|Credits|NewGame|Quit|Veils|Select...|Settings> [0|1|2 text size]
 *     Select, SelectCiro, SelectRapid (ten quick changes), SelectModal, SelectArena, SelectVeils (without its words) and
 *     SelectBack (from the arena option to Ciro and back to the menu)
 *   Ceniza.MenuDrift <-1..1|off>    holds the menu camera at one point of its swing
 *   Ceniza.Intro <seconds|off>      holds the opening with the logotype at that moment (with the settings in use)
 *   Ceniza.TextSize <0|1|2>         changes the player's text size (only with a throwaway -userdir: it is saved)
 * Brief is the title of a later start, with the reminder of the notice.
 * The first one writes settings and a saved game, so it only runs with a throwaway -userdir that holds both files.
 */

namespace
{
	/** True if the game was started with -userdir and this file is inside it: nothing of the player's can be touched. */
	bool IsThrowaway(const FString& File)
	{
		FString UserDir;
		if (!FParse::Value(FCommandLine::Get(), TEXT("userdir="), UserDir) || UserDir.IsEmpty() || File.IsEmpty())
		{
			return false;
		}
		return FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(File), FPaths::ConvertRelativePathToFull(UserDir));
	}

	/** A game just started with some Sparks: nothing in it that loading would have to correct. */
	Ceniza::FProgress MakeSampleProgress(const Ceniza::FGameCatalog& Catalog)
	{
		Ceniza::FProgress Progress = Ceniza::NewProgress(Catalog, TEXT("Ciro"));
		Ceniza::AddSparks(Progress, Catalog, 128);
		return Progress;
	}
} // namespace

bool FCenizaScreenHost::DebugShowFront(const FString& Screen, Ceniza::ETextSize TextSize)
{
	static const TCHAR* const Known[] = {TEXT("Notice"), TEXT("Brief"), TEXT("Menu"), TEXT("MenuNoSave"), TEXT("MenuBad"), TEXT("Credits"),
		TEXT("NewGame"), TEXT("Quit"), TEXT("Veils"), TEXT("Select"), TEXT("SelectCiro"), TEXT("SelectRapid"), TEXT("SelectModal"),
		TEXT("SelectArena"), TEXT("SelectVeils"), TEXT("SelectBack"), TEXT("Settings")};
	const bool bKnown = Algo::AnyOf(Known, [&Screen](const TCHAR* Name) { return Screen == Name; });

	const FCenizaUiContext Context = MakeContext();
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const Ceniza::FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	if (!bInstalled || !bKnown || !Context.Settings || !Catalog || Controller.GetPawn())
	{
		return false;
	}
	const FString SavePath = Adventure->GetSavePath();
	if (!IsThrowaway(SavePath) || !IsThrowaway(Context.Settings->GetFilePath()))
	{
		UE_LOG(LogTemp, Warning, TEXT("Ceniza.Front needs -userdir: the saved game and settings would be overwritten."));
		return false;
	}

	DebugHoldIntro(-1.0);
	Reminder->Hide();

	Ceniza::FSettings Settings = Context.Settings->GetSettings();
	Settings.TextSize = TextSize;
	Settings.bNoticeSeen = Screen != TEXT("Notice");
	Context.Settings->SetSettings(Settings);

	if (Screen == TEXT("MenuNoSave"))
	{
		CenizaSaveStorage::Delete(SavePath);
	}
	else if (Screen == TEXT("MenuBad"))
	{
		CenizaSaveStorage::Delete(SavePath);
		FFileHelper::SaveStringToFile(FString(TEXT("damaged on purpose")), *SavePath);
	}
	else
	{
		CenizaSaveStorage::Save(SavePath, MakeSampleProgress(*Catalog), *Catalog);
	}
	UE_LOG(LogTemp, Log, TEXT("Front screen %s with data in %s"), *Screen, *FPaths::ConvertRelativePathToFull(SavePath));

	bCorruptNoticeDone = true;
	bDataCleared = false;
	MenuFocus = ECenizaMenuItem::Default;
	if (Screen == TEXT("Notice"))
	{
		Flow.Begin(false);
	}
	else
	{
		Flow.BeginAtStart();
	}
	Show();
	if (Screen == TEXT("Brief"))
	{
		bReminderDue = true;
		ShowReminderIfDue();
	}

	if (Screen == TEXT("Credits"))
	{
		ShowCredits();
	}
	else if (Screen == TEXT("NewGame"))
	{
		AskNewGame();
	}
	else if (Screen == TEXT("Quit"))
	{
		AskQuit();
	}
	else if (Screen.StartsWith(TEXT("Select")))
	{
		DebugShowSelect(Screen);
	}
	else if (Screen == TEXT("Settings"))
	{
		OpenSettings();
	}
	else if (Screen == TEXT("Veils"))
	{
		if (const TSharedPtr<SCenizaMenuPage> Menu = MenuPage.Pin())
		{
			Menu->DebugHideWords();
		}
	}
	return true;
}

void FCenizaScreenHost::DebugHoldIntro(double Seconds)
{
	if (!bInstalled)
	{
		return;
	}
	const FCenizaUiContext Context = MakeContext();
	Ceniza::FBootIntroOptions Options;
	Options.bReduceMotion = Context.Settings && Context.Settings->IsReduceMotion();
	Options.bReduceFlashing = Context.Settings && Context.Settings->IsReduceFlashing();
	Root->SetVisibility(EVisibility::SelfHitTestInvisible);
	BootIntro->DebugHold(Options, Seconds);
}

bool FCenizaScreenHost::DebugSetTextSize(Ceniza::ETextSize TextSize)
{
	const FCenizaUiContext Context = MakeContext();
	if (!Context.Settings || !IsThrowaway(Context.Settings->GetFilePath()))
	{
		return false;
	}
	Ceniza::FSettings Settings = Context.Settings->GetSettings();
	Settings.TextSize = TextSize;
	Context.Settings->SetSettings(Settings);
	return true;
}

void FCenizaScreenHost::DebugShowSelect(const FString& Screen)
{
	if (Screen == TEXT("SelectBack"))
	{
		// Through the menu's own option, so the focus has somewhere to go back to.
		ChooseInMenu(ECenizaMenuItem::Arena);
	}
	else
	{
		ChooseCharacter(Screen == TEXT("SelectArena"));
	}
	const TSharedPtr<SCenizaSelectPage> Page = SelectPage.Pin();
	if (!Page.IsValid())
	{
		return;
	}
	if (Screen == TEXT("SelectCiro"))
	{
		Page->DebugFocus(1);
	}
	else if (Screen == TEXT("SelectRapid"))
	{
		// Much quicker than a change takes; the picture comes when all has settled.
		Page->DebugSwitch(10, 0.08);
	}
	else if (Screen == TEXT("SelectModal") || Screen == TEXT("SelectArena"))
	{
		AskChoice(0);
	}
	else if (Screen == TEXT("SelectVeils"))
	{
		Page->DebugHideWords();
	}
	else if (Screen == TEXT("SelectBack"))
	{
		Page->DebugFocus(1);
		// Once Ciro has come forward, back to the menu: nothing of the selection should be left in the picture.
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSPLambda(this,
												 [this](float)
												 {
													 LeaveSelect();
													 return false;
												 }),
			1.0f);
	}
}

namespace
{
	void RunFront(const TArray<FString>& Args, UWorld* World)
	{
		const ACenizaPlayerController* Controller = World ? Cast<ACenizaPlayerController>(World->GetFirstPlayerController()) : nullptr;
		FCenizaScreenHost* Screens = Controller ? Controller->DebugGetScreens() : nullptr;
		const int32 Size = Args.IsValidIndex(1) ? FMath::Clamp(FCString::Atoi(*Args[1]), 0, 2) : 0;
		if (!Screens || Args.IsEmpty() || !Screens->DebugShowFront(Args[0], static_cast<Ceniza::ETextSize>(Size)))
		{
			UE_LOG(LogTemp, Warning,
				TEXT("CAPTURE front screen not shown. Usage: Ceniza.Front <screen> [0|1|2], with -userdir and at the menus"));
		}
	}

	FCenizaScreenHost* ScreensOf(const UWorld* World)
	{
		const ACenizaPlayerController* Controller = World ? Cast<ACenizaPlayerController>(World->GetFirstPlayerController()) : nullptr;
		return Controller ? Controller->DebugGetScreens() : nullptr;
	}

	void RunIntro(const TArray<FString>& Args, UWorld* World)
	{
		FCenizaScreenHost* Screens = ScreensOf(World);
		if (!Screens || Args.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("Ceniza.Intro <seconds|off>"));
			return;
		}
		Screens->DebugHoldIntro(Args[0] == TEXT("off") ? -1.0 : FMath::Clamp(FCString::Atod(*Args[0]), 0.0, 5.0));
	}

	void RunTextSize(const TArray<FString>& Args, UWorld* World)
	{
		FCenizaScreenHost* Screens = ScreensOf(World);
		const int32 Size = Args.IsValidIndex(0) ? FMath::Clamp(FCString::Atoi(*Args[0]), 0, 2) : 0;
		if (!Screens || Args.IsEmpty() || !Screens->DebugSetTextSize(static_cast<Ceniza::ETextSize>(Size)))
		{
			UE_LOG(LogTemp, Warning, TEXT("Ceniza.TextSize <0|1|2>, with a throwaway -userdir"));
		}
	}

	void RunMenuDrift(const TArray<FString>& Args, UWorld* World)
	{
		ACenizaMenuStage* Stage = World ? ACenizaMenuStage::Find(*World) : nullptr;
		if (!Stage || Args.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("Ceniza.MenuDrift <-1..1|off>"));
			return;
		}
		TOptional<double> Share;
		if (Args[0] != TEXT("off"))
		{
			Share = FMath::Clamp(FCString::Atod(*Args[0]), -1.0, 1.0);
		}
		Stage->DebugPinDrift(Share);
	}

	FAutoConsoleCommandWithWorldAndArgs FrontCommand(TEXT("Ceniza.Front"),
		TEXT("Front screen with made-up data (needs -userdir). Usage: Ceniza.Front <screen> [0|1|2]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunFront));
	FAutoConsoleCommandWithWorldAndArgs IntroCommand(TEXT("Ceniza.Intro"),
		TEXT("Holds the opening with the logotype. Usage: Ceniza.Intro <seconds|off>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunIntro));
	FAutoConsoleCommandWithWorldAndArgs TextSizeCommand(TEXT("Ceniza.TextSize"),
		TEXT("Changes the text size (throwaway -userdir only). Usage: Ceniza.TextSize <0|1|2>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunTextSize));
	FAutoConsoleCommandWithWorldAndArgs MenuDriftCommand(TEXT("Ceniza.MenuDrift"),
		TEXT("Holds the menu camera. Usage: Ceniza.MenuDrift <-1..1|off>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunMenuDrift));
} // namespace

#endif
