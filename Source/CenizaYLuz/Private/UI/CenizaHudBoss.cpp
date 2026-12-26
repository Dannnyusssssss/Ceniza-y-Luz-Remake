#include "CenizaHud.h"

#include "CenizaHudParts.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "SCenizaBossBar.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"

using namespace CenizaHudParts;

/*
 * The boss's panel: name and life in words and as a bar, the stage, the armour and the warning of the attack under way. It sits at
 * the top; on a narrow screen (or with large text) it goes under the hearts. The camera is never touched by any of it.
 */

namespace
{
	/** Width of the panel's text, in design pixels. */
	constexpr float BossPanelWidth = 560.0f;
	/** From this width of the screen (design pixels) the panel fits between the hearts and the sparks. */
	constexpr float BossBesideHeartsWidth = 1280.0f;
	constexpr float BossTop = 24.0f;
	constexpr float BossTopUnderHearts = 128.0f;
	/** Where the notices start with no boss, under the top edge of the screen. */
	constexpr float NoticeTop = 140.0f;
	constexpr float NoticeUnderBoss = 8.0f;

	enum class EBossLine : uint8
	{
		Life,
		Stage,
		State,
		Warning,
	};
} // namespace

FCenizaBossHud FCenizaHud::GetBoss() const
{
	const UWorld* World = Controller.GetWorld();
	const UCenizaBossSubsystem* Boss = World ? World->GetSubsystem<UCenizaBossSubsystem>() : nullptr;
	return Boss ? Boss->GetHud() : FCenizaBossHud();
}

float FCenizaHud::GetBossTop() const
{
	FVector2D Screen = FVector2D::ZeroVector;
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->GetViewportSize(Screen);
	}
	return Screen.X / FMath::Max(GetScale(), 1.0f) >= BossBesideHeartsWidth ? BossTop : BossTopUnderHearts;
}

void FCenizaHud::RefreshBossTexts()
{
	const FCenizaBossHud Boss = GetBoss();
	const UCenizaTextSubsystem* Texts = TextsOf(Controller);
	if (!Boss.bShown || !Texts)
	{
		return;
	}
	// Written again only when what they say changes.
	const bool bSame = !BossLife.IsEmpty() && Boss.Health == ShownBoss.Health && Boss.MaxHealth == ShownBoss.MaxHealth &&
					   Boss.Stage == ShownBoss.Stage && Boss.bArmored == ShownBoss.bArmored && Boss.bStaggered == ShownBoss.bStaggered &&
					   Boss.WarningKey == ShownBoss.WarningKey;
	if (bSame)
	{
		return;
	}
	ShownBoss = Boss;
	BossLife = FText::Format(
		Texts->Get(TEXT("Hud.BossLife")), Texts->Get(Boss.NameKey), FText::AsNumber(Boss.Health), FText::AsNumber(Boss.MaxHealth));
	BossStage = FText::Format(Texts->Get(TEXT("Hud.BossPhase")), FText::AsNumber(Boss.Stage), FText::AsNumber(2));
	BossState = Boss.bArmored	  ? Texts->GetWithKeys(TEXT("Hud.BossArmor"))
				: Boss.bStaggered ? Texts->Get(TEXT("Hud.BossStagger"))
								  : FText::GetEmpty();
	BossWarning = Boss.WarningKey.IsNone() ? FText::GetEmpty() : Texts->Get(Boss.WarningKey);
}

TSharedRef<SWidget> FCenizaHud::MakeBossPanel()
{
	const auto Line = [this](EBossLine Which, int32 Size, bool bBold, const FLinearColor& Color) -> TSharedRef<STextBlock>
	{
		return SNew(STextBlock)
			.Text_Lambda(
				[this, Which]()
				{
					switch (Which)
					{
						case EBossLine::Life:
							return BossLife;
						case EBossLine::Stage:
							return BossStage;
						case EBossLine::State:
							return BossState;
						default:
							return BossWarning;
					}
				})
			.Font(CenizaUi::Font(Size, bBold))
			.ColorAndOpacity(Color)
			.Justification(ETextJustify::Center)
			.WrapTextAt(BossPanelWidth);
	};
	const TSharedRef<SVerticalBox> Lines =
		SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Line(EBossLine::Life, CenizaUi::BodySize, true, CenizaUi::TextColor)] +
		SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.0f, 6.0f)[SNew(SCenizaBossBar)
					.Fraction_Lambda([this]() { return static_cast<float>(GetBoss().Fraction); })
					.Mark_Lambda([this]() { return static_cast<float>(GetBoss().SecondStageAt); })
					.Armored_Lambda([this]() { return GetBoss().bArmored; })
					.Staggered_Lambda([this]() { return GetBoss().bStaggered; })] +
		SVerticalBox::Slot().AutoHeight()[Line(EBossLine::Stage, CenizaUi::SmallSize, false, CenizaUi::TextColor)] +
		SVerticalBox::Slot().AutoHeight()[SNew(SBox).Visibility_Lambda(
			[this]() { return BossState.IsEmpty() ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; })[Line(
			EBossLine::State, CenizaUi::SmallSize, true, CenizaUi::TextColor)]] +
		// The line of the warning keeps its place: the panel does not jump with each attack.
		SVerticalBox::Slot()
			.AutoHeight()[SNew(SBox).MinDesiredHeight(34.0f)[Line(EBossLine::Warning, CenizaUi::BodySize, true, CenizaUi::AccentColor)]];
	return SNew(SBox)
		.WidthOverride(BossPanelWidth + 32.0f)
		.Visibility_Lambda(
			[this]()
			{
				RefreshBossTexts();
				return IsShown() && GetBoss().bShown ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
			})[SNew(SBorder).BorderImage(CenizaUi::Solid()).BorderBackgroundColor(BossPanel).Padding(FMargin(16.0f, 10.0f))[Lines]];
}

TSharedRef<SWidget> FCenizaHud::MakeTopCentre(const TSharedRef<SWidget>& NoticeBox)
{
	// The boss above, the notices under it (or where they always were, with no boss).
	return SNew(SVerticalBox) +
		   SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SBox).Padding_Lambda(
			   [this]() { return FMargin(0.0f, GetBoss().bShown ? GetBossTop() : 0.0f, 0.0f, 0.0f); })[MakeBossPanel()]] +
		   SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SBox).Padding_Lambda(
			   [this]() { return FMargin(0.0f, GetBoss().bShown ? NoticeUnderBoss : NoticeTop, 0.0f, 0.0f); })[NoticeBox]];
}
