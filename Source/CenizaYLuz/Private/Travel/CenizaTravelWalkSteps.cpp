// Development only: the machinery of the automated walk (CenizaTravelWalkthrough.cpp). Not in Shipping.
#include "CenizaTravelWalk.h"

#if !UE_BUILD_SHIPPING

#include "CenizaAdventureSubsystem.h"
#include "CenizaCatalog.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTravelRules.h"
#include "CenizaTravelSubsystem.h"
#include "CenizaZoneSubsystem.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "InputKeyEventArgs.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaWalk, Log, All);

namespace CenizaTravelWalk
{
	using namespace Ceniza;

	ACenizaPlayerController* FWalk::Controller() const
	{
		UWorld* Now = World();
		return Now ? Cast<ACenizaPlayerController>(Now->GetFirstPlayerController()) : nullptr;
	}

	ACenizaPlayerCharacter* FWalk::Hero() const
	{
		const ACenizaPlayerController* Player = Controller();
		return Player ? Cast<ACenizaPlayerCharacter>(Player->GetPawn()) : nullptr;
	}

	UCenizaTravelSubsystem* FWalk::Travel() const
	{
		return Instance->GetSubsystem<UCenizaTravelSubsystem>();
	}

	UCenizaAdventureSubsystem* FWalk::Adventure() const
	{
		return Instance->GetSubsystem<UCenizaAdventureSubsystem>();
	}

	UCenizaSettingsSubsystem* FWalk::SettingsSubsystem() const
	{
		return Instance->GetSubsystem<UCenizaSettingsSubsystem>();
	}

	FName FWalk::ZoneNow() const
	{
		const UWorld* Now = World();
		return Now ? Adventure()->ZoneOfWorld(*Now) : FName();
	}

	void FWalk::Start()
	{
		UE_LOG(LogCenizaWalk, Display, TEXT("WALK start: %d steps."), Steps.Num());
		StepStarted = FPlatformTime::Seconds();
		// The ticker's delegate keeps the walk alive.
		const TSharedRef<FWalk> Self = AsShared();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Self](float DeltaTime) { return Self->Tick(DeltaTime); }));
	}

	bool FWalk::Tick(float DeltaTime)
	{
		if (!Instance.IsValid())
		{
			return false;
		}
		if (!Steps.IsValidIndex(Index))
		{
			LogTimes(TEXT("at the end"));
			UE_LOG(LogCenizaWalk, Display, TEXT("WALK done: %d passed, %d failed."), Passed, Failed);
			FPlatformMisc::RequestExit(false);
			return false;
		}
		const FStep& Step = Steps[Index];
		const bool bDone = Step.Poll();
		if (!bDone && FPlatformTime::Seconds() - StepStarted < Step.Timeout)
		{
			return true;
		}
		if (!bDone)
		{
			Check(false, FString::Printf(TEXT("waited %.0f s for: %s"), Step.Timeout, *Step.What));
		}
		++Index;
		StepStarted = FPlatformTime::Seconds();
		return true;
	}

	void FWalk::Do(TFunction<void()> Action)
	{
		Steps.Add({[Action = MoveTemp(Action)]()
			{
				Action();
				return true;
			},
			30.0, FString()});
	}

	void FWalk::Wait(const TCHAR* What, TFunction<bool()> Done, double Timeout)
	{
		Steps.Add({MoveTemp(Done), Timeout, What});
	}

	void FWalk::Pause(double Seconds)
	{
		Steps.Add({[this, Seconds]() { return FPlatformTime::Seconds() - StepStarted >= Seconds; }, Seconds + 5.0, TEXT("a pause")});
	}

	void FWalk::Check(bool bOk, const FString& What)
	{
		if (bOk)
		{
			++Passed;
			UE_LOG(LogCenizaWalk, Display, TEXT("WALK PASS %s"), *What);
		}
		else
		{
			++Failed;
			UE_LOG(LogCenizaWalk, Warning, TEXT("WALK FAIL %s"), *What);
		}
	}

	void FWalk::LogTimes(const TCHAR* When)
	{
		UE_LOG(LogCenizaWalk, Display, TEXT("WALK times %s: %d plain crossings, control back between %.2f and %.2f s."), When, Crossings,
			Shortest, Longest);
	}

	void FWalk::Arrived(const FString& What, FName Zone)
	{
		const ACenizaPlayerCharacter* Character = Hero();
		const FString Times = FString::Printf(
			TEXT("%s: control %.2f s, level change %.2f s"), *What, Travel()->DebugControlSeconds(), Travel()->DebugLoadSeconds());
		Check(!Travel()->IsTravelling(), Times);
		if (!Zone.IsNone())
		{
			Check(ZoneNow() == Zone, What + TEXT(": in ") + Zone.ToString());
		}
		Check(Character && Character->GetCharacterMovement()->IsMovingOnGround() && Character->GetActorLocation().Z > -500.0,
			What + TEXT(": character on the ground"));
		Check(!Travel()->DebugHasLayer(), What + TEXT(": no veil left"));
	}

	void FWalk::Journey(const FString& What, TFunction<void()> Ask, FName Zone)
	{
		Do(MoveTemp(Ask));
		Wait(TEXT("the journey to end"), [this]() { return !Travel()->IsTravelling(); }, 40.0);
		Pause(0.2);
		Do([this, What, Zone]() { Arrived(What, Zone); });
		if (!Zone.IsNone())
		{
			Pause(4.0);
			Do(
				[this, What]()
				{
					Check(FMath::IsNearlyEqual(Travel()->GetHudAlpha(), 1.0f) && !Travel()->IsBannerUp() &&
							  Controller()->IsGameplayActive() && !World()->IsPaused(),
						What + TEXT(": HUD back, name gone, not paused"));
				});
		}
	}

	void FWalk::ToTitle(const FString& What)
	{
		Do([this]() { Controller()->ReturnToStart(); });
		Wait(TEXT("the title"), [this]() { return !Travel()->IsTravelling(); }, 40.0);
		Pause(1.0);
		Do(
			[this, What]()
			{
				Check(Controller() && !Controller()->IsGameplayActive() && !Travel()->DebugHasLayer(),
					FString::Printf(TEXT("%s: menu up, control %.2f s"), *What, Travel()->DebugControlSeconds()));
			});
	}

	void FWalk::PlaceOutside(const TCHAR* ExitId)
	{
		UCenizaZoneSubsystem* Zone = World()->GetSubsystem<UCenizaZoneSubsystem>();
		const FGameCatalog* Catalog = Adventure()->GetCatalog();
		const FExitDef* Exit = Catalog->FindExit(ExitId);
		const FZoneDef* Here = Exit ? Catalog->FindZone(Exit->Zone) : nullptr;
		if (!Zone || !Here)
		{
			Check(false, FString::Printf(TEXT("no exit %s"), ExitId));
			return;
		}
		const FVector2D Heading = ExitHeading(Here->Bounds, Exit->Area);
		const double HalfDepth = FMath::Abs(Exit->Area.GetExtent() | Heading);
		Zone->DebugPlace(Exit->Area.GetCenter() - Heading * (HalfDepth + Catalog->PlayerRadius + 110.0),
			FMath::RadiansToDegrees(FMath::Atan2(Heading.Y, Heading.X)));
	}

	void FWalk::PlaceTouching(const TCHAR* ExitId)
	{
		UCenizaZoneSubsystem* Zone = World()->GetSubsystem<UCenizaZoneSubsystem>();
		const FGameCatalog* Catalog = Adventure()->GetCatalog();
		const FExitDef* Exit = Catalog->FindExit(ExitId);
		const FZoneDef* Here = Exit ? Catalog->FindZone(Exit->Zone) : nullptr;
		if (!Zone || !Here)
		{
			return;
		}
		const FVector2D Heading = ExitHeading(Here->Bounds, Exit->Area);
		const double HalfDepth = FMath::Abs(Exit->Area.GetExtent() | Heading);
		Zone->DebugPlace(Exit->Area.GetCenter() - Heading * (HalfDepth + Catalog->PlayerRadius - 5.0),
			FMath::RadiansToDegrees(FMath::Atan2(Heading.Y, Heading.X)));
	}

	void FWalk::Press(const FKey& Key, bool bDown)
	{
		if (ACenizaPlayerController* Player = Controller())
		{
			FViewport* const Viewport = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
			Player->InputKey(FInputKeyEventArgs(Viewport, FInputDeviceId::CreateFromInternalId(0), Key, bDown ? IE_Pressed : IE_Released,
				bDown ? 1.0f : 0.0f, false, FPlatformTime::Cycles64()));
		}
	}

	void FWalk::SlateKey(const FKey& Key)
	{
		if (FSlateApplication::IsInitialized())
		{
			FSlateApplication& Slate = FSlateApplication::Get();
			Slate.ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
			Slate.ProcessKeyUpEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
		}
	}

	void FWalk::Defeat()
	{
		if (ACenizaPlayerCharacter* Character = Hero())
		{
			Character->DebugDefeat();
		}
	}

	void FWalk::Cross(const TCHAR* ExitId, const FString& What, bool bVerbose, EDuring During)
	{
		const FName Exit(ExitId);
		Do([this, Exit]() { PlaceOutside(*Exit.ToString()); });
		Pause(0.4);
		Do(
			[this]()
			{
				bActed = false;
				Press(EKeys::W, true);
			});
		Wait(TEXT("the exit to be taken"), [this]() { return Travel()->IsTravelling(); }, 8.0);
		Do(
			[this]()
			{
				WalkFrom = Hero() ? Hero()->GetActorLocation() : FVector::ZeroVector;
				WalkTo = WalkFrom;
			});
		Wait(
			TEXT("the ink to close"),
			[this]()
			{
				if (Travel()->DebugTimeline().GetPhase() != ETravelPhase::Card && Hero())
				{
					WalkTo = Hero()->GetActorLocation();
					return false;
				}
				return true;
			},
			8.0);
		Do(
			[this, During, What]()
			{
				if (During == EDuring::Keys)
				{
					SlateKey(EKeys::Escape);
					SlateKey(EKeys::I);
				}
				if (During == EDuring::FocusLoss)
				{
					static_cast<FGenericApplicationMessageHandler&>(FSlateApplication::Get()).OnApplicationActivationChanged(false);
				}
				UE_LOG(LogCenizaWalk, Display, TEXT("WALK %s: walked out %.0f cm."), *What, FVector::Dist2D(WalkFrom, WalkTo));
			});
		Wait(
			TEXT("the control back"),
			[this, During]()
			{
				if (During == EDuring::Skip && !bActed && Travel()->DebugTimeline().CanSkip())
				{
					bActed = true;
					SlateKey(EKeys::Enter);
				}
				return !Travel()->IsTravelling();
			},
			40.0);
		const FGameCatalog* Catalog = Adventure()->GetCatalog();
		const FExitDef* Def = Catalog ? Catalog->FindExit(Exit) : nullptr;
		const FName To = Def ? Def->ToZone : FName();
		const FName ToEntry = Def ? Def->ToEntry : FName();
		Pause(0.3);
		Do(
			[this, What, To, ToEntry, During, bVerbose]()
			{
				const ACenizaPlayerCharacter* Character = Hero();
				// The key is still down on the keyboard: none of it must reach the game until it is pressed again. (Paused on the
				// spot by a lost focus, the body keeps the speed it arrived with.)
				if (During != EDuring::FocusLoss)
				{
					Check(Character && Character->GetVelocity().Size2D() < 5.0, What + TEXT(": what was held does not go on"));
				}
				Press(EKeys::W, false);
				Arrived(What, To);
				const FZoneDef* Zone = Adventure()->GetCatalog()->FindZone(To);
				const int32 Entry = Zone ? Zone->Entries.Find(ToEntry) : INDEX_NONE;
				if (Character && Zone && Zone->EntryPositions.IsValidIndex(Entry))
				{
					const double In = FVector2D::Distance(FVector2D(Character->GetActorLocation()), Zone->EntryPositions[Entry]);
					Check(In > 40.0, FString::Printf(TEXT("%s: walked in %.0f cm"), *What, In));
				}
				const double Seconds = Travel()->DebugControlSeconds();
				if (During == EDuring::Skip)
				{
					// 2.50 s with a quick load; a slower one adds its own time, never up to the 4.30 of reading it through.
					Check(Seconds < 4.0, FString::Printf(TEXT("%s: skipped, control %.2f s"), *What, Seconds));
				}
				else if (bVerbose || Travel()->DebugLoadSeconds() < 2.0)
				{
					Shortest = Crossings == 0 ? Seconds : FMath::Min(Shortest, Seconds);
					Longest = FMath::Max(Longest, Seconds);
					++Crossings;
				}
				if (During == EDuring::Keys)
				{
					Check(!World()->IsPaused() && Controller()->IsGameplayActive(), What + TEXT(": no pause, no inventory"));
				}
				if (During == EDuring::FocusLoss)
				{
					Check(World()->IsPaused() && Controller()->GetPauseState().WasPausedByFocusLoss(),
						What + TEXT(": paused once the control was back"));
					static_cast<FGenericApplicationMessageHandler&>(FSlateApplication::Get()).OnApplicationActivationChanged(true);
					Controller()->ResumeGame();
				}
			});
		Pause(4.0);
		Do(
			[this, What, To]()
			{
				Check(!Travel()->IsTravelling() && ZoneNow() == To, What + TEXT(": no bounce back"));
				Check(FMath::IsNearlyEqual(Travel()->GetHudAlpha(), 1.0f) && !Travel()->IsBannerUp() && !World()->IsPaused(),
					What + TEXT(": HUD back, name gone, not paused"));
			});
	}

	void FWalk::Fail(const TCHAR* ExitId, int32 Mode, const FString& What)
	{
		const FName Exit(ExitId);
		Do([this, Exit]() { PlaceOutside(*Exit.ToString()); });
		Pause(0.4);
		Do(
			[this, Mode]()
			{
				Travel()->DebugSetFailure(Mode);
				Press(EKeys::W, true);
			});
		Wait(TEXT("the exit to be taken"), [this]() { return Travel()->IsTravelling(); }, 8.0);
		Do([this]() { bActed = false; });
		Wait(
			TEXT("the way back"),
			[this]()
			{
				bActed |= Travel()->DebugTimeline().HasFailed();
				return !Travel()->IsTravelling();
			},
			40.0);
		const FExitDef* Def = Adventure()->GetCatalog() ? Adventure()->GetCatalog()->FindExit(Exit) : nullptr;
		const FName From = Def ? Def->Zone : FName();
		Pause(1.0);
		Do(
			[this, What, From]()
			{
				Press(EKeys::W, false);
				// Not left armed for the next journey if this one never started.
				Travel()->DebugSetFailure(0);
				Check(bActed, What + TEXT(": the card told of the failure"));
				Arrived(What, From);
				Check(Adventure()->GetProgress().Place.Zone == From && Adventure()->ReadSave().Parse.Progress.Place.Zone == From,
					What + TEXT(": the saved place is the origin"));
				Check(Controller()->IsGameplayActive() && !World()->IsPaused(), What + TEXT(": playing"));
			});
		Pause(3.0);
		Do([this, What, From]() { Check(!Travel()->IsTravelling() && ZoneNow() == From, What + TEXT(": stays there")); });
	}
} // namespace CenizaTravelWalk

#endif
