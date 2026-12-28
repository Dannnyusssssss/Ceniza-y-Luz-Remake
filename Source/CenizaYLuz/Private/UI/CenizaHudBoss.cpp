#include "CenizaHud.h"

#include "CenizaHudParts.h"
#include "CenizaHudRules.h"
#include "CenizaPlayerController.h"
#include "CenizaTextSubsystem.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"

#include "SCenizaBossBar.h"

using namespace CenizaUi;
using namespace CenizaHudParts;

/*
 * The boss's block: name and life in one line, the bar, one line with the warning of the attack under way (or else the state
 * of the armour, or the stage) and one for the last message. It is kept short so the boss stays in sight; where it would
 * reach the hearts it goes under them. The camera is never touched by any of it.
 */

namespace
{
	/** Room the block's lines may take across, in design pixels, for each text size (the bar stays at 720). */
	constexpr float BossWidths[] = {720.0f, 800.0f, 880.0f};

	float BossWidth(const FCenizaKit& Kit)
	{
		return BossWidths[FMath::Clamp(static_cast<int32>(Kit.TextSize), 0, static_cast<int32>(UE_ARRAY_COUNT(BossWidths)) - 1)];
	}
} // namespace

FCenizaBossHud FCenizaHud::GetBoss() const
{
	const UWorld* World = Controller.GetWorld();
	const UCenizaBossSubsystem* Subsystem = World ? World->GetSubsystem<UCenizaBossSubsystem>() : nullptr;
	return Subsystem ? Subsystem->GetHud() : FCenizaBossHud();
}

float FCenizaHud::GetBossTop() const
{
	const float Beside = (Screen.X - BossWidth(Kit)) * 0.5f;
	const FVector2D Life = Vitals.IsValid() ? Vitals->GetDesiredSize() : FVector2D::ZeroVector;
	if (Metric::SafeSide + Life.X <= Beside)
	{
		return BossTop;
	}
	return Metric::SafeTop + static_cast<float>(Life.Y);
}

void FCenizaHud::RefreshBossTexts()
{
	const UCenizaTextSubsystem* Texts = GetTexts();
	if (!Boss.bShown || !Texts)
	{
		return;
	}
	// Written again only when what they say changes.
	const bool bSame = !bKeysStale && !BossLife.IsEmpty() && Boss.Health == ShownBoss.Health && Boss.MaxHealth == ShownBoss.MaxHealth &&
					   Boss.Stage == ShownBoss.Stage && Boss.bArmored == ShownBoss.bArmored && Boss.bStaggered == ShownBoss.bStaggered &&
					   Boss.WarningKey == ShownBoss.WarningKey;
	if (bSame)
	{
		return;
	}
	ShownBoss = Boss;
	BossLife = FText::Format(
		Texts->Get(TEXT("Hud.BossLife")), Texts->Get(Boss.NameKey), Texts->Number(Boss.Health), Texts->Number(Boss.MaxHealth));
	BossLineColor = Color::Cream();
	switch (Ceniza::PickBossLine(!Boss.WarningKey.IsNone(), Boss.bArmored, Boss.bStaggered))
	{
		case Ceniza::EBossLine::Warning:
			BossUnderBar = Texts->Get(Boss.WarningKey);
			BossLineColor = Color::Light();
			break;
		case Ceniza::EBossLine::Armor:
			BossUnderBar = Texts->GetWithKeys(TEXT("Hud.BossArmor"));
			break;
		case Ceniza::EBossLine::Stagger:
			BossUnderBar = Texts->Get(TEXT("Hud.BossStagger"));
			break;
		default:
			BossUnderBar = FText::Format(Texts->Get(TEXT("Hud.BossPhase")), Texts->Number(Boss.Stage), Texts->Number(2));
			break;
	}
}

TSharedRef<SWidget> FCenizaHud::MakeBossPanel()
{
	// Each line in a box a little over its text: the block stays short and does not jump with what it says.
	const auto Row = [this](ETextStyle Style, TAttribute<FText> Words, TAttribute<FSlateColor> Color)
	{
		const TSharedRef<STextBlock> Block = Line(Kit, Style, Words, Color::Cream());
		Block->SetColorAndOpacity(Color);
		return SNew(SBox).HeightOverride(TextPx(Style, Kit.TextSize) * BossLineBox).HAlign(HAlign_Center).VAlign(VAlign_Top)[Block];
	};
	const TSharedRef<SVerticalBox> Lines =
		SNew(SVerticalBox) +
		SVerticalBox::Slot().AutoHeight()[Row(
			ETextStyle::Data, TAttribute<FText>::CreateLambda([this]() { return BossLife; }), FSlateColor(Color::Cream()))] +
		SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.0f, BossBarGap + BarRim)[SNew(SCenizaBossBar)
					.Fraction_Lambda([this]() { return static_cast<float>(Boss.Fraction); })
					.Mark_Lambda([this]() { return static_cast<float>(Boss.SecondStageAt); })
					.Armored_Lambda([this]() { return Boss.bArmored; })
					.Staggered_Lambda([this]() { return Boss.bStaggered; })] +
		SVerticalBox::Slot().AutoHeight()[Row(ETextStyle::Data, TAttribute<FText>::CreateLambda([this]() { return BossUnderBar; }),
			TAttribute<FSlateColor>::CreateLambda([this]() { return FSlateColor(BossLineColor); }))] +
		// The game's messages do not pile on the block: one at a time, under its lines.
		SVerticalBox::Slot().AutoHeight()[Row(ETextStyle::Label,
			TAttribute<FText>::CreateLambda(
				[this]()
				{
					const FText* Words = IsHeldByJourney() ? nullptr : Notices.FindNewest(FPlatformTime::Seconds());
					return Words ? *Words : FText::GetEmpty();
				}),
			FSlateColor(Color::Light()))];
	return SNew(SBox)
		.Visibility_Lambda([this]() { return Boss.bShown ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		.Padding_Lambda([this]() { return FMargin(0.0f, GetBossTop(), 0.0f, 0.0f); })[Lines];
}
