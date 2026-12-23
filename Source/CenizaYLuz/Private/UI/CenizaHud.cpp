#include "CenizaHud.h"

#include "CenizaArenaSubsystem.h"
#include "CenizaEnemyActor.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaPlayerController.h"
#include "CenizaSettingsChoices.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTextFormat.h"
#include "CenizaTextSubsystem.h"
#include "CenizaUiStyle.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "SCenizaHearts.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace Ceniza;

namespace
{
	/** The HUD is drawn under the screens (10) and over the game. */
	constexpr int32 HudZOrder = 5;
	/** How long a notice stays, in seconds. They are read, not hurried: no timer anywhere asks the player for anything. */
	constexpr double WaveNoticeSeconds = 3.5;
	constexpr double ArenaNoticeSeconds = 6.0;
	constexpr double ZoneNoticeSeconds = 6.0;
	/** Width at which a long notice wraps, in design pixels. */
	constexpr float NoticeWrapWidth = 820.0f;
	/** In a zone the lock hint shows with an enemy this close, in cm. */
	constexpr double LockHintRange = 1500.0;
	/** Two notices at most on screen at once. */
	constexpr int32 NoticeLines = 2;
	/** Panel colour: dark and mostly solid, so the text keeps its contrast over any scene. */
	const FLinearColor HudPanel = FLinearColor(0.055f, 0.043f, 0.070f, 0.82f);

	TSharedRef<SWidget> Panel(const TSharedRef<SWidget>& Content, float PadX = 16.0f, float PadY = 10.0f)
	{
		return SNew(SBorder).BorderImage(CenizaUi::Solid()).BorderBackgroundColor(HudPanel).Padding(FMargin(PadX, PadY))[Content];
	}

	TSharedRef<SWidget> Label(TAttribute<FText> Text, int32 Size = CenizaUi::SmallSize, bool bBold = false)
	{
		return SNew(STextBlock).Text(Text).Font(CenizaUi::Font(Size, bBold)).ColorAndOpacity(CenizaUi::TextColor);
	}

	const UCenizaTextSubsystem* TextsOf(const ACenizaPlayerController& Controller)
	{
		const UGameInstance* Instance = Controller.GetGameInstance();
		return Instance ? Instance->GetSubsystem<UCenizaTextSubsystem>() : nullptr;
	}
} // namespace

FCenizaHud::FCenizaHud(ACenizaPlayerController& InController) : Controller(InController) {}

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

bool FCenizaHud::IsShown() const
{
	return GetHero() && Controller.IsGameplayActive();
}

UCenizaZoneSubsystem* FCenizaHud::GetZone() const
{
	UWorld* World = Controller.GetWorld();
	return World ? World->GetSubsystem<UCenizaZoneSubsystem>() : nullptr;
}

bool FCenizaHud::IsArenaOn() const
{
	const UCenizaArenaSubsystem* Arena = GetArena();
	return Arena && Arena->IsRunning();
}

bool FCenizaHud::IsWaveOn() const
{
	const UCenizaArenaSubsystem* Arena = GetArena();
	return Arena && Arena->IsWaveMode();
}

bool FCenizaHud::IsZoneOn() const
{
	const UCenizaZoneSubsystem* Zone = GetZone();
	return Zone && Zone->IsReady();
}

FText FCenizaHud::GetSparksText() const
{
	const UCenizaZoneSubsystem* Zone = GetZone();
	const UCenizaTextSubsystem* Texts = TextsOf(Controller);
	if (!Zone || !Texts)
	{
		return FText::GetEmpty();
	}
	return FText::Format(FText::FromString(TEXT("{0}: {1}")), Texts->Get(TEXT("Hud.Sparks")), FText::AsNumber(Zone->GetSparks()));
}

EVisibility FCenizaHud::GetPromptVisibility() const
{
	const UCenizaZoneSubsystem* Zone = GetZone();
	return Zone && !Zone->GetPrompt().Key.IsNone() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

FText FCenizaHud::GetPromptText()
{
	const UCenizaZoneSubsystem* Zone = GetZone();
	const UCenizaTextSubsystem* Texts = TextsOf(Controller);
	const UGameInstance* Instance = Controller.GetGameInstance();
	const UCenizaSettingsSubsystem* Settings = Instance ? Instance->GetSubsystem<UCenizaSettingsSubsystem>() : nullptr;
	if (!Zone || !Texts || !Settings)
	{
		return FText::GetEmpty();
	}
	const FCenizaZonePrompt& Prompt = Zone->GetPrompt();
	const bool bGamepad = Texts->IsUsingGamepad();
	const int32 Slot = bGamepad ? KeyboardSlotCount : 0;
	const FString& Bound = Settings->GetSettings().Bindings.Get(EGameAction::Interact).Slots[Slot];
	if (!(Prompt == ShownPrompt) || bGamepad != bShownGamepad || Bound != ShownPromptKeys || PromptText.IsEmpty())
	{
		ShownPrompt = Prompt;
		bShownGamepad = bGamepad;
		ShownPromptKeys = Bound;
		FText Action = Prompt.Key.IsNone() ? FText::GetEmpty() : Texts->Get(Prompt.Key);
		if (!Prompt.ArgKey.IsNone())
		{
			Action = FText::Format(Action, Texts->Get(Prompt.ArgKey));
		}
		PromptText = FText::Format(Texts->Get(TEXT("Prompt.Press")), Texts->GetWithKeys(TEXT("Prompt.Key")), Action);
	}
	return PromptText;
}

void FCenizaHud::TakeZoneMessages()
{
	UCenizaZoneSubsystem* Zone = GetZone();
	const UCenizaTextSubsystem* Texts = TextsOf(Controller);
	FZoneMessage Message;
	while (Zone && Texts && Zone->PopMessage(Message))
	{
		FText Text = Texts->GetWithKeys(Message.Key);
		if (Message.Numbers.Num() == 1)
		{
			Text = FText::Format(Text, FText::AsNumber(Message.Numbers[0]));
		}
		else if (Message.Numbers.Num() > 1)
		{
			Text = FText::Format(Text, FText::AsNumber(Message.Numbers[0]), FText::AsNumber(Message.Numbers[1]));
		}
		AddNotice(Text, ZoneNoticeSeconds);
	}
}

float FCenizaHud::GetScale() const
{
	const UGameInstance* Instance = Controller.GetGameInstance();
	const UCenizaSettingsSubsystem* Settings = Instance ? Instance->GetSubsystem<UCenizaSettingsSubsystem>() : nullptr;
	return Settings ? static_cast<float>(GetTextScale(Settings->GetSettings().TextSize)) : 1.0f;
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
	BindArena();

	const TSharedRef<SCenizaHearts> Hearts = SNew(SCenizaHearts)
												 .Quarters_Lambda(
													 [this]()
													 {
														 const ACenizaPlayerCharacter* Hero = GetHero();
														 return Hero ? Hero->GetHealth().GetQuarters() : 0;
													 })
												 .MaxQuarters_Lambda(
													 [this]()
													 {
														 const ACenizaPlayerCharacter* Hero = GetHero();
														 return Hero ? Hero->GetHealth().GetMaxQuarters() : 0;
													 })
												 .QuartersPerHeart_Lambda(
													 [this]()
													 {
														 const ACenizaPlayerCharacter* Hero = GetHero();
														 return Hero ? Hero->GetHealthParams().QuartersPerHeart : 4;
													 });
#if WITH_ACCESSIBILITY
	// A screen reader reads the label, not the shapes.
	Hearts->SetAccessibleBehavior(EAccessibleBehavior::Custom, TAttribute<FText>::CreateLambda([this]() { return GetHeartsLabel(); }));
#endif

	TSharedRef<SVerticalBox> NoticeBox = SNew(SVerticalBox);
	for (int32 Line = 0; Line < NoticeLines; ++Line)
	{
		NoticeBox->AddSlot()
			.AutoHeight()
			.Padding(0.0f, 4.0f)
			.HAlign(HAlign_Center)[SNew(SBox).MaxDesiredWidth(1000.0f).Visibility_Lambda(
				[this, Line]() { return GetNoticeVisibility(Line); })[Panel(SNew(STextBlock)
																				.Text_Lambda([this, Line]() { return GetNoticeText(Line); })
																				.Font(CenizaUi::Font(CenizaUi::HeadingSize, true))
																				.ColorAndOpacity(CenizaUi::AccentColor)
																				.Justification(ETextJustify::Center)
																				.WrapTextAt(NoticeWrapWidth),
				28.0f, 14.0f)]];
	}

	const auto ShownWhenPlaying = [this]() { return IsShown() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; };
	const auto ShownInArena = [this]() { return IsShown() && IsArenaOn() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; };
	const auto ShownInWaves = [this]() { return IsShown() && IsWaveOn() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; };
	const auto ShownInZone = [this]() { return IsShown() && IsZoneOn() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; };

	SAssignNew(Root, SDPIScaler)
		.DPIScale_Lambda(
			[this]()
			{
				return GetScale();
			})[SNew(SOverlay) +
			   SOverlay::Slot()
				   .HAlign(HAlign_Left)
				   .VAlign(VAlign_Top)
				   .Padding(32.0f, 24.0f)[SNew(SBox).Visibility_Lambda(
					   ShownWhenPlaying)[Panel(SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Hearts] +
											   SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f,
												   0.0f)[Label(TAttribute<FText>::CreateLambda([this]() { return GetHeartsLabel(); }))])]] +
			   SOverlay::Slot()
				   .HAlign(HAlign_Right)
				   .VAlign(VAlign_Top)
				   .Padding(32.0f,
					   24.0f)[SNew(SVerticalBox) +
							  SVerticalBox::Slot().AutoHeight()[SNew(SBox).Visibility_Lambda(ShownInWaves)[Panel(
								  Label(TAttribute<FText>::CreateLambda([this]() { return GetWaveText(); }), CenizaUi::BodySize, true))]] +
							  SVerticalBox::Slot().AutoHeight()[SNew(SBox).Visibility_Lambda(ShownInZone)[Panel(Label(
								  TAttribute<FText>::CreateLambda([this]() { return GetSparksText(); }), CenizaUi::BodySize, true))]]] +
			   SOverlay::Slot()
				   .HAlign(HAlign_Center)
				   .VAlign(VAlign_Top)
				   .Padding(0.0f, 140.0f, 0.0f, 0.0f)[SNew(SBox).Visibility_Lambda(ShownWhenPlaying)[NoticeBox]] +
			   SOverlay::Slot()
				   .HAlign(HAlign_Center)
				   .VAlign(VAlign_Bottom)
				   .Padding(0.0f, 0.0f, 0.0f, 40.0f)
					   [SNew(SVerticalBox) +
						   SVerticalBox::Slot()
							   .AutoHeight()
							   .Padding(0.0f, 4.0f)
							   .HAlign(HAlign_Center)[SNew(SBox).Visibility_Lambda(
								   ShownInZone)[SNew(SBox).Visibility_Lambda([this]() { return GetPromptVisibility(); })[Panel(Label(
								   TAttribute<FText>::CreateLambda([this]() { return GetPromptText(); }), CenizaUi::BodySize, true))]]] +
						   SVerticalBox::Slot().AutoHeight()[SNew(SBox).Visibility_Lambda(ShownInArena)
								   [SNew(SVerticalBox) +
									   SVerticalBox::Slot()
										   .AutoHeight()
										   .Padding(0.0f, 4.0f)
										   .HAlign(HAlign_Center)[SNew(SBox).Visibility_Lambda([this]() { return GetLockNameVisibility(); })
												   [Panel(Label(TAttribute<FText>::CreateLambda([this]() { return GetLockName(); }),
													   CenizaUi::BodySize, true))]] +
									   SVerticalBox::Slot()
										   .AutoHeight()
										   .Padding(0.0f, 4.0f)
										   .HAlign(HAlign_Center)[SNew(SBox).Visibility_Lambda([this]()
											   { return IsLockHintOn() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
												   [Panel(Label(TAttribute<FText>::CreateLambda([this]() { return GetLockHint(); })))]]]]]];
	Root->SetVisibility(EVisibility::SelfHitTestInvisible);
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

FText FCenizaHud::GetHeartsLabel() const
{
	const ACenizaPlayerCharacter* Hero = GetHero();
	const UCenizaTextSubsystem* Texts = TextsOf(Controller);
	if (!Hero || !Texts)
	{
		return FText::GetEmpty();
	}
	const FPlayerHealth& Health = Hero->GetHealth();
	const double PerHeart = FMath::Max(Hero->GetHealthParams().QuartersPerHeart, 1);
	// The decimal separator is the texts' (a comma in Spanish), not the machine's.
	const FString Fraction = FormatDecimal(Health.GetQuarters() / PerHeart, 2, Texts->GetString(TEXT("Format.DecimalSeparator")));
	return FText::Format(
		Texts->Get(TEXT("Hud.HeartsLabel")), FText::FromString(Fraction), FText::AsNumber(Health.GetHearts(Hero->GetHealthParams())));
}

FText FCenizaHud::GetWaveText() const
{
	const UCenizaArenaSubsystem* Arena = GetArena();
	const UCenizaTextSubsystem* Texts = TextsOf(Controller);
	if (!Arena || !Texts)
	{
		return FText::GetEmpty();
	}
	const FWaveRunner& Runner = Arena->GetRunner();
	return FText::Format(FText::FromString(TEXT("{0} {1}   {2} {3}")), Texts->Get(TEXT("Hud.Wave")),
		FText::AsNumber(Runner.GetWaveNumber() + Runner.GetLoopCount() * Runner.GetWaveCount()), Texts->Get(TEXT("Hud.Enemies")),
		FText::AsNumber(Arena->GetActiveEnemyCount()));
}

void FCenizaHud::AddNotice(const FText& Text, double Seconds)
{
	if (Notices.Num() >= NoticeLines)
	{
		Notices.RemoveAt(0);
	}
	Notices.Add({Text, FPlatformTime::Seconds() + Seconds});
}

void FCenizaHud::OnArenaEvent(const FLogicEvent& Event)
{
	const UCenizaTextSubsystem* Texts = TextsOf(Controller);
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
			AddNotice(FText::Format(Texts->Get(TEXT("Hud.WaveStarted")), FText::AsNumber(FMath::RoundToInt(Event.Value) + Passed)),
				WaveNoticeSeconds);
			break;
		case ELogicEventType::WaveCleared:
			AddNotice(FText::Format(Texts->Get(TEXT("Hud.WaveCleared")), FText::AsNumber(FMath::RoundToInt(Event.Value) + Passed)),
				WaveNoticeSeconds);
			break;
		case ELogicEventType::ArenaCompleted:
			AddNotice(Texts->Get(TEXT("Arena.Completed")), ArenaNoticeSeconds);
			break;
		default:
			break;
	}
}

FText FCenizaHud::GetNoticeText(int32 Index) const
{
	return Notices.IsValidIndex(Index) ? Notices[Index].Text : FText::GetEmpty();
}

EVisibility FCenizaHud::GetNoticeVisibility(int32 Index)
{
	// The arena may have started after the HUD was put up: bind then (the check is cheap).
	BindArena();
	TakeZoneMessages();
	return Notices.IsValidIndex(Index) && FPlatformTime::Seconds() < Notices[Index].Expires ? EVisibility::SelfHitTestInvisible
																							: EVisibility::Collapsed;
}

bool FCenizaHud::IsLockHintOn() const
{
	const ACenizaPlayerCharacter* Hero = GetHero();
	const UCenizaArenaSubsystem* Arena = GetArena();
	if (!Hero || !Arena)
	{
		return false;
	}
	if (Arena->IsWaveMode())
	{
		return true;
	}
	const FVector From = Hero->GetActorLocation();
	bool bNear = false;
	Arena->ForEachActiveEnemy([&bNear, &From](ACenizaEnemy& Enemy)
		{ bNear |= FVector::DistSquared2D(Enemy.GetActorLocation(), From) < FMath::Square(LockHintRange); });
	return bNear;
}

FText FCenizaHud::GetLockHint() const
{
	const UCenizaTextSubsystem* Texts = TextsOf(Controller);
	return Texts ? Texts->GetWithKeys(TEXT("Hud.LockOnHint")) : FText::GetEmpty();
}

FText FCenizaHud::GetLockName() const
{
	const ACenizaPlayerCharacter* Hero = GetHero();
	const ACenizaEnemy* Target = Hero ? Hero->GetLockedEnemy() : nullptr;
	const UCenizaTextSubsystem* Texts = TextsOf(Controller);
	if (!Target || !Texts)
	{
		return FText::GetEmpty();
	}
	return FText::Format(Texts->Get(TEXT("Hud.LockOn")), Texts->Get(Target->GetDef().NameKey));
}

EVisibility FCenizaHud::GetLockNameVisibility() const
{
	const ACenizaPlayerCharacter* Hero = GetHero();
	return Hero && Hero->GetLockedEnemy() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}
