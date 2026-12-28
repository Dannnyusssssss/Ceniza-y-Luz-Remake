// Development only: every kind of journey taken for real, one after another, with its times and checks. Not in Shipping.
//   Ceniza.Travel.Walk    in a game started at the title with a throwaway -userdir (it writes the saved game); it quits
#include "CenizaTravelWalk.h"

#if !UE_BUILD_SHIPPING

#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaCatalog.h"
#include "CenizaProgress.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTravelSubsystem.h"
#include "CenizaZoneSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

/* The list of what is walked. The machinery is in CenizaTravelWalkSteps.cpp. */

namespace CenizaTravelWalk
{
	using namespace Ceniza;

	void FWalk::PlanStart()
	{
		Wait(TEXT("title ready"), [this]() { return Controller() && !Travel()->IsTravelling(); }, 30.0);
		Pause(1.0);
		Journey(TEXT("new game"), [this]() { Controller()->StartNewAdventure(TEXT("Alba")); }, TEXT("Lumbre"));
		Do(
			[this]()
			{
				// Everything opened, so the six exits can be taken.
				FProgress& Progress = Adventure()->GetProgress();
				Progress.Flags.AddUnique(StoryFlags::BladeTaken);
				for (const FGateDef& Gate : Adventure()->GetCatalog()->Gates)
				{
					Progress.Gates.AddUnique(Gate.Id);
				}
				Check(Adventure()->SaveGame(), TEXT("unlocked game saved"));
			});
		Pause(4.0);
		ToTitle(TEXT("back to title"));
		Journey(TEXT("continue"), [this]() { Controller()->ContinueAdventure(); }, TEXT("Lumbre"));
	}

	void FWalk::PlanExits()
	{
		for (const TCHAR* Exit : {TEXT("Lumbre.ToBosque"), TEXT("Bosque.ToCienaga"), TEXT("Cienaga.ToCueva"), TEXT("Cueva.ToCienaga"),
				 TEXT("Cienaga.ToBosque"), TEXT("Bosque.ToLumbre")})
		{
			Cross(Exit, FString::Printf(TEXT("exit %s"), Exit));
		}
		for (int32 Round = 1; Round <= 10; ++Round)
		{
			Cross(TEXT("Lumbre.ToBosque"), FString::Printf(TEXT("round %d out"), Round), false);
			Cross(TEXT("Bosque.ToLumbre"), FString::Printf(TEXT("round %d back"), Round), false);
		}
		Do([this]() { LogTimes(TEXT("after the ten round trips")); });
	}

	void FWalk::PlanVariants()
	{
		Cross(TEXT("Lumbre.ToBosque"), TEXT("skipped with Enter"), false, EDuring::Skip);
		Cross(TEXT("Bosque.ToLumbre"), TEXT("Escape and inventory on the way"), false, EDuring::Keys);
		Cross(TEXT("Lumbre.ToBosque"), TEXT("focus lost on the way"), false, EDuring::FocusLoss);
		Do([this]() { Travel()->DebugSetDelay(5.0); });
		Cross(TEXT("Bosque.ToLumbre"), TEXT("5 s slow load"), false);
		Do([this]() { Travel()->DebugSetDelay(0.0); });
		Do(
			[this]()
			{
				FSettings Settings = SettingsSubsystem()->GetSettings();
				Settings.bReduceFlashing = true;
				Settings.bReduceMotion = true;
				SettingsSubsystem()->SetSettings(Settings);
			});
		Cross(TEXT("Lumbre.ToBosque"), TEXT("reduced flashing and motion"), false);
		Do(
			[this]()
			{
				FSettings Settings = SettingsSubsystem()->GetSettings();
				Settings.bReduceFlashing = false;
				Settings.bReduceMotion = false;
				SettingsSubsystem()->SetSettings(Settings);
			});
		Cross(TEXT("Bosque.ToLumbre"), TEXT("home again"), false);
	}

	void FWalk::PlanFailures()
	{
		Fail(TEXT("Lumbre.ToBosque"), 1, TEXT("missing level, seen before opening"));
		Fail(TEXT("Lumbre.ToBosque"), 2, TEXT("missing level, failed by the engine"));
		Cross(TEXT("Lumbre.ToBosque"), TEXT("after the failures"), false);
		Fail(TEXT("Bosque.ToCienaga"), 2, TEXT("failed by the engine, origin reopened"));

		// Coming back after falling, to a beacon of another zone.
		Do([this]() { Adventure()->GetProgress().Beacon = TEXT("Lumbre.Plaza"); });
		Do([this]() { Defeat(); });
		Wait(TEXT("death screen"), [this]() { return !Controller()->IsGameplayActive(); }, 15.0);
		Journey(TEXT("respawn in another zone"), [this]() { Controller()->RetryAfterDeath(); }, TEXT("Lumbre"));
		Do([this]() { Check(Hero() && !Hero()->IsDefeated(), TEXT("respawn: standing again")); });
		PlanDeathAtExit();
	}

	void FWalk::PlanDeathAtExit()
	{
		Pause(2.0);
		Do([this]() { PlaceOutside(TEXT("Lumbre.ToBosque")); });
		Pause(0.5);
		Do(
			[this]()
			{
				Defeat();
				PlaceTouching(TEXT("Lumbre.ToBosque"));
			});
		Pause(1.0);
		Do([this]() { Check(!Travel()->IsTravelling() && ZoneNow() == TEXT("Lumbre"), TEXT("death at the exit: no journey")); });
		Wait(TEXT("death screen at the exit"), [this]() { return !Controller()->IsGameplayActive(); }, 15.0);
		Do([this]() { Controller()->RetryAfterDeath(); });
		Pause(2.0);
		Do(
			[this]()
			{
				Check(!Travel()->IsTravelling() && ZoneNow() == TEXT("Lumbre") && Controller()->IsGameplayActive() && Hero() &&
						  !Hero()->IsDefeated(),
					TEXT("death at the exit: back and playing"));
			});
	}

	void FWalk::PlanMenu()
	{
		// Coming back after falling does not save (beacons and exits do): saved here, so "continue" has a known place.
		Do([this]() { Check(Adventure()->SaveGame(), TEXT("saved before leaving")); });
		ToTitle(TEXT("to title before the arena"));
		Journey(TEXT("arena"), [this]() { Controller()->StartArenaSession(TEXT("Alba")); }, NAME_None);
		Do(
			[this]()
			{
				const UCenizaArenaSubsystem* Arena = World()->GetSubsystem<UCenizaArenaSubsystem>();
				Check(Arena && Arena->IsRunning(), TEXT("arena: running"));
			});
		Pause(1.0);
		ToTitle(TEXT("from the arena to title"));

		// A saved game whose zone does not open: the menu again, the save as it was.
		Do(
			[this]()
			{
				SavedZone = Adventure()->ReadSave().Parse.Progress.Place.Zone;
				Travel()->DebugSetFailure(1);
				Controller()->ContinueAdventure();
			});
		Wait(TEXT("menu failure over"), [this]() { return !Travel()->IsTravelling(); }, 30.0);
		Pause(1.0);
		Do(
			[this]()
			{
				Check(Controller() && !Controller()->IsGameplayActive(), TEXT("failed continue: the menu is back"));
				Check(Adventure()->ReadSave().Parse.Progress.Place.Zone == SavedZone && !SavedZone.IsNone(),
					TEXT("failed continue: the saved place is untouched"));
				Check(!Travel()->DebugHasLayer(), TEXT("failed continue: nothing left on screen"));
			});
		Journey(TEXT("continue after the failure"), [this]() { Controller()->ContinueAdventure(); }, TEXT("Lumbre"));
	}

	void Run(UWorld* World)
	{
		UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
		UCenizaAdventureSubsystem* Adventure = Instance ? Instance->GetSubsystem<UCenizaAdventureSubsystem>() : nullptr;
		const UCenizaSettingsSubsystem* Settings = Instance ? Instance->GetSubsystem<UCenizaSettingsSubsystem>() : nullptr;
		FString UserDir;
		const bool bThrowaway = Adventure && Settings && FParse::Value(FCommandLine::Get(), TEXT("userdir="), UserDir) &&
								!UserDir.IsEmpty() &&
								FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(Adventure->GetSavePath()),
									FPaths::ConvertRelativePathToFull(UserDir));
		if (!bThrowaway)
		{
			UE_LOG(LogTemp, Warning, TEXT("Ceniza.Travel.Walk needs -userdir: it writes over the saved game."));
			return;
		}
		const TSharedRef<FWalk> Walk = MakeShared<FWalk>(*Instance);
		Walk->PlanStart();
		Walk->PlanExits();
		Walk->PlanVariants();
		Walk->PlanFailures();
		Walk->PlanMenu();
		Walk->Start();
	}

	namespace
	{
		FAutoConsoleCommandWithWorld WalkCommand(TEXT("Ceniza.Travel.Walk"),
			TEXT("Takes every kind of journey and checks it, then quits. Needs -userdir."),
			FConsoleCommandWithWorldDelegate::CreateStatic(&Run));
	} // namespace
} // namespace CenizaTravelWalk

#endif
