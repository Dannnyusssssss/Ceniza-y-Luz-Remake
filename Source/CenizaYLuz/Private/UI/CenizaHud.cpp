#include "CenizaHud.h"

#include "CenizaArenaSubsystem.h"
#include "CenizaEnemyActor.h"
#include "CenizaHudParts.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaPlayerController.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTextFormat.h"
#include "CenizaTextSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "Widgets/Layout/SBox.h"

#include "Kit/SCenizaActionIcon.h"

using namespace Ceniza;

namespace
{
	/** The HUD is drawn under the screens (10) and over the game. */
	constexpr int32 HudZOrder = 5;
	/** How long a notice stays, in seconds. They are read, not hurried: no timer anywhere asks the player for anything. */
	constexpr double WaveNoticeSeconds = 3.5;
	constexpr double ArenaNoticeSeconds = 6.0;
	/** An enemy this close counts as a fight, in cm. */
	constexpr double FightRange = 1500.0;
} // namespace

FCenizaHud::FCenizaHud(ACenizaPlayerController& InController, const TSharedRef<FCenizaUiDevice>& InDevice) : Controller(InController)
{
	Kit.Device = InDevice;
}

FCenizaHud::~FCenizaHud()
{
	Remove();
}

const ACenizaPlayerCharacter* FCenizaHud::GetHero() const
{
	return Cast<ACenizaPlayerCharacter>(Controller.GetPawn());
}

UCenizaArenaSubsystem* FCenizaHud::GetArena() const
{
	UWorld* World = Controller.GetWorld();
	return World ? World->GetSubsystem<UCenizaArenaSubsystem>() : nullptr;
}

UCenizaZoneSubsystem* FCenizaHud::GetZone() const
{
	UWorld* World = Controller.GetWorld();
	return World ? World->GetSubsystem<UCenizaZoneSubsystem>() : nullptr;
}

const UCenizaTextSubsystem* FCenizaHud::GetTexts() const
{
	return Kit.Texts.Get();
}

const FSettings* FCenizaHud::GetSettings() const
{
	const UCenizaSettingsSubsystem* Settings = Kit.Settings.Get();
	return Settings ? &Settings->GetSettings() : nullptr;
}

bool FCenizaHud::IsShown() const
{
	return GetHero() && Controller.IsGameplayActive();
}

bool FCenizaHud::IsWaveOn() const
{
	const UCenizaArenaSubsystem* Arena = GetArena();
	return Arena && Arena->IsWaveMode();
}

bool FCenizaHud::IsFightOn() const
{
	const ACenizaPlayerCharacter* Hero = GetHero();
	const UCenizaArenaSubsystem* Arena = GetArena();
	if (!Hero || !Arena)
	{
		return false;
	}
	if (Arena->IsWaveMode() || Boss.bShown)
	{
		return true;
	}
	const FVector From = Hero->GetActorLocation();
	bool bNear = false;
	Arena->ForEachActiveEnemy([&bNear, &From](ACenizaEnemy& Enemy)
		{ bNear |= FVector::DistSquared2D(Enemy.GetActorLocation(), From) < FMath::Square(FightRange); });
	return bNear;
}

void FCenizaHud::BindArena()
{
	UCenizaArenaSubsystem* Arena = GetArena();
	if (Arena && BoundArena.Get() != Arena)
	{
		Arena->OnArenaEvent.AddRaw(this, &FCenizaHud::OnArenaEvent);
		BoundArena = Arena;
	}
}

bool FCenizaHud::Install()
{
	if (bInstalled)
	{
		return true;
	}
	if (!FSlateApplication::IsInitialized() || !GEngine || !GEngine->GameViewport)
	{
		return false;
	}
	if (UGameInstance* Instance = Controller.GetGameInstance())
	{
		Kit.Texts = Instance->GetSubsystem<UCenizaTextSubsystem>();
		Kit.Settings = Instance->GetSubsystem<UCenizaSettingsSubsystem>();
	}
	if (const FSettings* Settings = GetSettings())
	{
		Kit.TextSize = Settings->TextSize;
		Kit.bReduceMotion = Settings->bReduceMotion;
	}
	Abilities[0].Id = AbilityIds::Pulse;
	Abilities[0].NameKey = TEXT("Hud.Pulse");
	Abilities[1].Id = AbilityIds::Dash;
	Abilities[1].NameKey = TEXT("Hud.Dash");
	BindArena();

	Root = SNew(SCenizaHudRoot).OnFrame(SCenizaHudRoot::FOnFrame::CreateSP(this, &FCenizaHud::Refresh));
	// Nothing on it is ever clicked: the pointer and its buttons go through to the game.
	Root->SetVisibility(EVisibility::HitTestInvisible);
	Build();
	GEngine->GameViewport->AddViewportWidgetContent(Root.ToSharedRef(), HudZOrder);
	bInstalled = true;
	return true;
}

void FCenizaHud::Remove()
{
	if (UCenizaArenaSubsystem* Arena = BoundArena.Get())
	{
		Arena->OnArenaEvent.RemoveAll(this);
	}
	BoundArena.Reset();
	if (!bInstalled)
	{
		return;
	}
	bInstalled = false;
	if (Root.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Root.ToSharedRef());
	}
	Root.Reset();
}

void FCenizaHud::Refresh(const FVector2f& Size, float DeltaSeconds)
{
	const FSettings* Settings = GetSettings();
	if (!Settings)
	{
		return;
	}
	Screen = Size;
	Kit.bReduceMotion = Settings->bReduceMotion;
	if (Settings->TextSize != Kit.TextSize)
	{
		Kit.TextSize = Settings->TextSize;
		bKeysStale = true;
		Build();
	}
	// The arena may have started after the HUD was put up.
	BindArena();

	const bool bPaused = Controller.GetPauseState().IsPaused();
	if (bWasPaused && !bPaused)
	{
		// What to do next is there again after the pause menu: no key of its own is needed to ask for it.
		Visibility.RecallObjective();
	}
	bWasPaused = bPaused;

	const EUiDevice Device = Kit.Device->Get();
	bKeysStale |= Device != ShownDevice;
	ShownDevice = Device;
	const bool bShown = IsShown();
	if (!bShown)
	{
		// A menu is up: the keys may be bound anew behind it.
		bKeysStale = true;
	}

	Boss = GetBoss();
	const bool bHeld = !bShown || IsHeldByJourney();
	if (!bHeld)
	{
		TakeZoneMessages();
	}

	const double Now = FPlatformTime::Seconds();
	FHudFacts Facts;
	Facts.bCombat = IsFightOn();
	Facts.bHeld = bHeld;
	Facts.bAlwaysVisible = Settings->bHudAlwaysVisible;
	bLockHint = Facts.bCombat;
	if (const ACenizaPlayerCharacter* Hero = GetHero())
	{
		Facts.Quarters = Hero->GetHealth().GetQuarters();
		Facts.MaxQuarters = Hero->GetHealth().GetMaxQuarters();
	}
	if (const UCenizaZoneSubsystem* Zone = GetZone(); Zone && Zone->IsReady())
	{
		Facts.Sparks = Zone->GetSparks();
		Facts.Objective = Zone->GetObjectiveKey();
	}
	const FHudOpacity Opacity = Visibility.Update(Facts, DeltaSeconds);
	Vitals->SetRenderOpacity(Opacity.Vitals);
	SparksBox->SetRenderOpacity(Opacity.Sparks);
	ObjectiveBox->SetRenderOpacity(Opacity.Objective);

	if (!bShown)
	{
		return;
	}
	RefreshVitals(Now);
	RefreshWave();
	RefreshZone();
	RefreshBossTexts();
	if (bKeysStale)
	{
		RefreshKeyTexts();
		bKeysStale = false;
	}
}

void FCenizaHud::RefreshVitals(double Now)
{
	const ACenizaPlayerCharacter* Hero = GetHero();
	const FSettings* Settings = GetSettings();
	if (!Hero || !Settings)
	{
		return;
	}
	const int32 Quarters = Hero->GetHealth().GetQuarters();
	const int32 Max = Hero->GetHealth().GetMaxQuarters();
	bLowLife = IsLowLife(Quarters, Max, Hero->GetHealthParams().QuartersPerHeart);
	LastPieceScale = bLowLife ? LowLifeScale(Now, Settings->bReduceMotion || Settings->bReduceFlashing) : 1.0f;
	if (Quarters != ShownQuarters || Max != ShownMaxQuarters)
	{
		ShownQuarters = Quarters;
		ShownMaxQuarters = Max;
		HeartsLabel = MakeHeartsLabel();
	}
}

FText FCenizaHud::MakeHeartsLabel() const
{
	const ACenizaPlayerCharacter* Hero = GetHero();
	const UCenizaTextSubsystem* Texts = GetTexts();
	if (!Hero || !Texts)
	{
		return FText::GetEmpty();
	}
	const FPlayerHealth& Health = Hero->GetHealth();
	const double PerHeart = FMath::Max(Hero->GetHealthParams().QuartersPerHeart, 1);
	// The decimal separator is the texts' (a comma in Spanish), not the machine's.
	const FString Fraction = FormatDecimal(Health.GetQuarters() / PerHeart, 2, Texts->GetString(TEXT("Format.DecimalSeparator")));
	return FText::Format(
		Texts->Get(TEXT("Hud.HeartsLabel")), FText::FromString(Fraction), Texts->Number(Health.GetHearts(Hero->GetHealthParams())));
}

void FCenizaHud::RefreshWave()
{
	const UCenizaArenaSubsystem* Arena = GetArena();
	const UCenizaTextSubsystem* Texts = GetTexts();
	if (!Arena || !Texts || !Arena->IsWaveMode())
	{
		return;
	}
	const FWaveRunner& Runner = Arena->GetRunner();
	const int32 Wave = Runner.GetWaveNumber() + Runner.GetLoopCount() * Runner.GetWaveCount();
	const int32 Enemies = Arena->GetActiveEnemyCount();
	if (Wave != ShownWave || Enemies != ShownEnemies)
	{
		ShownWave = Wave;
		ShownEnemies = Enemies;
		WaveText = FText::Format(FText::FromString(TEXT("{0} {1}   {2} {3}")), Texts->Get(TEXT("Hud.Wave")), Texts->Number(Wave),
			Texts->Get(TEXT("Hud.Enemies")), Texts->Number(Enemies));
	}
}

void FCenizaHud::RefreshKeyTexts()
{
	const UCenizaTextSubsystem* Texts = GetTexts();
	if (!Texts)
	{
		return;
	}
	for (FAbilityLine& Ability : Abilities)
	{
		Ability.Name = Texts->GetWithKeys(Ability.NameKey);
	}
	LockHint = Texts->GetWithKeys(TEXT("Hud.LockOnHint"));
	// The prompt's key is drawn again too: it may have another width.
	if (PromptIcon.IsValid())
	{
		PromptIcon->SetContent(SNew(SCenizaActionIcon, Kit).Prompt(ECenizaPrompt::Game).Action(EGameAction::Interact));
	}
}

void FCenizaHud::AddNotice(const FText& Text, double Seconds)
{
	Notices.Add(Text, Seconds, FPlatformTime::Seconds());
}

void FCenizaHud::OnArenaEvent(const FLogicEvent& Event)
{
	const UCenizaTextSubsystem* Texts = GetTexts();
	if (!Texts)
	{
		return;
	}
	const UCenizaArenaSubsystem* Arena = GetArena();
	// The wave number the player sees keeps counting over the laps (wave 7 is the first of the second lap).
	const int32 Passed = Arena ? Arena->GetRunner().GetLoopCount() * Arena->GetRunner().GetWaveCount() : 0;
	switch (Event.Type)
	{
		case ELogicEventType::WaveStarted:
			AddNotice(FText::Format(Texts->Get(TEXT("Hud.WaveStarted")), Texts->Number(FMath::RoundToInt(Event.Value) + Passed)),
				WaveNoticeSeconds);
			break;
		case ELogicEventType::WaveCleared:
			AddNotice(FText::Format(Texts->Get(TEXT("Hud.WaveCleared")), Texts->Number(FMath::RoundToInt(Event.Value) + Passed)),
				WaveNoticeSeconds);
			break;
		case ELogicEventType::ArenaCompleted:
			AddNotice(Texts->Get(TEXT("Arena.Completed")), ArenaNoticeSeconds);
			break;
		default:
			break;
	}
}
