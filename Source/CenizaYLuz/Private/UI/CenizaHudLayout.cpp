#include "CenizaHud.h"

#include "CenizaHudParts.h"
#include "CenizaPlayerController.h"
#include "CenizaTextSubsystem.h"
#include "CenizaTravelSubsystem.h"
#include "HAL/PlatformTime.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

#include "Kit/CenizaUiArt.h"
#include "Kit/SCenizaActionIcon.h"
#include "Kit/SCenizaArt.h"
#include "SCenizaAbilityDial.h"
#include "SCenizaHearts.h"

using namespace Ceniza;
using namespace CenizaUi;
using namespace CenizaHudParts;

/* The widgets of the HUD, in design pixels (1920 x 1080). They stand on the safe margin, ringed, with nothing behind. */

namespace
{
	/** Widths at which the words wrap. */
	constexpr float ObjectiveWidth = 520.0f;
	constexpr float NoticeWidth = 760.0f;
	constexpr float PromptWidth = 900.0f;
	/** Height of the interaction prompt, from the top of the screen. */
	constexpr float PromptAt = 0.68f;
	/** A piece of life, per text size, and how many to a row: a row never reaches the boss's block in the middle. */
	constexpr float PieceSizes[] = {48.0f, 56.0f, 64.0f};
	constexpr int32 PiecesPerRow[] = {8, 7, 6};
	constexpr float LowIconShare = 0.7f;

	const FMargin Edge(Metric::SafeSide, Metric::SafeTop);
} // namespace

void FCenizaHud::Build()
{
	const TSharedRef<SConstraintCanvas> Middle = SNew(SConstraintCanvas);
	Middle->AddSlot().Anchors(FAnchors(0.5f, PromptAt)).Alignment(FVector2D(0.5, 0.5)).AutoSize(true)[MakePrompt()];

	const TSharedRef<SOverlay> Layers = SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)[MakeVitals()] +
										SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(Edge)[MakeTopRight()] +
										SOverlay::Slot()[Middle] +
										SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top)[MakeBossPanel()] +
										SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top)[MakeNotices()] +
										SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(Edge)[MakeAbilities()] +
										SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(Edge)[MakeLock()];
	Layers->SetVisibility(
		TAttribute<EVisibility>::CreateLambda([this]() { return IsShown() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; }));
	Root->SetContent(WrapForJourney(Layers));
}

TSharedRef<SWidget> FCenizaHud::MakeVitals()
{
	const int32 Size = static_cast<int32>(Kit.TextSize);
	const float Piece = PieceSizes[Size];
	const float Growth = FHudTiming().PulseGrowth;

	const TSharedRef<SCenizaHearts> Hearts = SNew(SCenizaHearts)
												 .Quarters_Lambda([this]() { return FMath::Max(ShownQuarters, 0); })
												 .MaxQuarters_Lambda([this]() { return FMath::Max(ShownMaxQuarters, 0); })
												 .PieceSize(Piece)
												 .PerRow(PiecesPerRow[Size])
												 .Growth(Growth)
												 .LastScale_Lambda([this]() { return LastPieceScale; });
#if WITH_ACCESSIBILITY
	// A screen reader reads the label, not the shapes.
	Hearts->SetAccessibleBehavior(EAccessibleBehavior::Custom, TAttribute<FText>::CreateLambda([this]() { return HeartsLabel; }));
#endif

	const float IconSize = Piece * LowIconShare;
	const float Ring = static_cast<float>(OutlineFor(TextPx(ETextStyle::Data, Kit.TextSize)));
	const TSharedRef<SWidget> Low = SNew(SBox).Visibility_Lambda(
		[this]()
		{
			return bLowLife ? EVisibility::HitTestInvisible : EVisibility::Hidden;
		})[SNew(SCenizaArt).Art(CenizaUiArt::EArt::Warning).Side(IconSize).Tint(Color::Light()).Ring(Ring)];

	const TSharedRef<SWidget> Life =
		SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Hearts] +
		SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Metric::SmallGap, 0.0f, 0.0f, 0.0f)[Low];
	Vitals = Life;

	const float Coin = TextPx(ETextStyle::Data, Kit.TextSize) * 1.25f;
	const TSharedRef<STextBlock> Number =
		Line(Kit, ETextStyle::Data, TAttribute<FText>::CreateLambda([this]() { return SparksText; }), Color::Cream());
#if WITH_ACCESSIBILITY
	Number->SetAccessibleBehavior(EAccessibleBehavior::Custom, TAttribute<FText>::CreateLambda([this]() { return SparksLabel; }));
#endif
	const TSharedRef<SWidget> Sparks = SNew(SBox).Visibility_Lambda(
		[this]()
		{
			return SparksText.IsEmpty() || IsWaveOn() ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible;
		})[SNew(SHorizontalBox) +
		   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SCenizaArt).Art(CenizaUiArt::EArt::Sparks).Side(Coin).Ring(Ring)] +
		   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Metric::SmallGap, 0.0f, 0.0f, 0.0f)[Number]];
	SparksBox = Sparks;

	return SNew(SVerticalBox) +
		   SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(Metric::SafeSide, Metric::SafeTop, 0.0f, 0.0f)[Life] +
		   SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(Metric::SafeSide, Metric::SmallGap, 0.0f, 0.0f)[Sparks];
}

TSharedRef<SWidget> FCenizaHud::MakeTopRight()
{
	const auto Heading = [this](const TCHAR* Key)
	{
		return Line(Kit, ETextStyle::Label,
			TAttribute<FText>::CreateLambda([this, Key]() { return GetTexts() ? GetTexts()->Get(Key) : FText::GetEmpty(); }),
			Color::Light());
	};
	const TSharedRef<SWidget> Objective = SNew(SBox).Visibility_Lambda(
		[this]()
		{
			return ObjectiveText.IsEmpty() || Boss.bShown || IsHeldByJourney() ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible;
		})[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Heading(TEXT("Hud.Objective"))] +
		   SVerticalBox::Slot().AutoHeight()[Line(Kit, ETextStyle::Label,
			   TAttribute<FText>::CreateLambda([this]() { return ObjectiveText; }), Color::Cream(), ObjectiveWidth)]];
	ObjectiveBox = Objective;

	return SNew(SVerticalBox) +
		   SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[SNew(SBox).Visibility_Lambda(
			   [this]() { return IsWaveOn() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })[Line(
			   Kit, ETextStyle::Data, TAttribute<FText>::CreateLambda([this]() { return WaveText; }), Color::Cream())]] +
		   SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[Objective];
}

TSharedRef<SWidget> FCenizaHud::MakeNotices()
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	for (int32 Index = 0; Index < FNoticeQueue::Lines; ++Index)
	{
		Box->AddSlot().AutoHeight().HAlign(HAlign_Center)[SNew(SBox).Visibility_Lambda(
			[this, Index]()
			{
				return !Boss.bShown && !IsHeldByJourney() && Notices.Find(Index, FPlatformTime::Seconds())
						   ? EVisibility::SelfHitTestInvisible
						   : EVisibility::Collapsed;
			})[Line(Kit, ETextStyle::Body,
			TAttribute<FText>::CreateLambda(
				[this, Index]()
				{
					const FText* Words = Notices.Find(Index, FPlatformTime::Seconds());
					return Words ? *Words : FText::GetEmpty();
				}),
			Color::Light(), NoticeWidth, ETextJustify::Center)]];
	}
	return SNew(SBox).Padding_Lambda([this]() { return FMargin(0.0f, GetNoticeTop(), 0.0f, 0.0f); })[Box];
}

TSharedRef<SWidget> FCenizaHud::MakePrompt()
{
	const TSharedRef<STextBlock> Words =
		Line(Kit, ETextStyle::Body, TAttribute<FText>::CreateLambda([this]() { return PromptText; }), Color::Cream(), PromptWidth);
	// Not while the boss is fought: nothing is to be read over the fight.
	const TSharedRef<SBox> Block = SNew(SBox).Visibility_Lambda(
		[this]()
		{
			return PromptText.IsEmpty() || Boss.bShown ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible;
		})[SNew(SHorizontalBox) +
		   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SAssignNew(PromptIcon, SBox)
				   .Padding(FMargin(0.0f, 0.0f, Metric::SmallGap, 0.0f))
				   .Visibility_Lambda([this]() { return ShownPrompt.bPlain ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
					   [SNew(SCenizaActionIcon, Kit).Prompt(ECenizaPrompt::Game).Action(EGameAction::Interact).OverScene(true)]] +
		   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words]];
#if WITH_ACCESSIBILITY
	// Read as a whole: which key and what for.
	Words->SetAccessibleBehavior(EAccessibleBehavior::Custom, TAttribute<FText>::CreateLambda([this]() { return PromptLabel; }));
#endif
	return Block;
}

TSharedRef<SWidget> FCenizaHud::MakeAbilities()
{
	const float Icon = TextPx(ETextStyle::Label, Kit.TextSize) * 2.6f;
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	Box->AddSlot().AutoHeight().HAlign(HAlign_Left)[MakeCounter()];
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Abilities); ++Index)
	{
		// The Pulse is the first: its charges stand beside its dial, and with none left the words say so.
		const bool bPulse = Index == 0;
		const TSharedRef<SWidget> Wait = Line(Kit, ETextStyle::Label,
			TAttribute<FText>::CreateLambda(
				[this, Index]()
				{
					const bool bNone = Index == 0 && Pips.bSpent && GetTexts();
					return bNone ? GetTexts()->Get(TEXT("Hud.NoCharges")) : Abilities[Index].Wait;
				}),
			Color::Light());
		const TSharedRef<SHorizontalBox> State = SNew(SHorizontalBox);
		if (bPulse)
		{
			State->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, Metric::SmallGap, 0.0f)[MakeCharges()];
		}
		State->AddSlot().AutoWidth().VAlign(VAlign_Center)[Wait];
		const TSharedRef<SWidget> Words =
			SNew(SVerticalBox) +
			SVerticalBox::Slot().AutoHeight()[Line(Kit, ETextStyle::Label,
				TAttribute<FText>::CreateLambda([this, Index]() { return Abilities[Index].Name; }), Color::Cream())] +
			SVerticalBox::Slot().AutoHeight()[State];
		Box->AddSlot()
			.AutoHeight()
			.HAlign(HAlign_Left)
			.Padding(0.0f, Metric::SmallGap, 0.0f, 0.0f)[SNew(SBox).Visibility_Lambda(
				[this, Index]()
				{
					return Abilities[Index].bShown ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
				})[SNew(SHorizontalBox) +
				   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SCenizaAbilityDial)
						   .Art(Index == 0 ? CenizaUiArt::EArt::Pulse : CenizaUiArt::EArt::Dash)
						   .Size(Icon)
						   .FractionLeft_Lambda([this, Index]() { return Index == 0 && Pips.bSpent ? 1.0f : Abilities[Index].Fraction; })] +
				   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Metric::SmallGap, 0.0f, 0.0f, 0.0f)[Words]]];
	}
	return Box;
}

TSharedRef<SWidget> FCenizaHud::MakeLock()
{
	return SNew(SVerticalBox) +
		   SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SBox).Visibility_Lambda(
			   [this]() { return LockName.IsEmpty() ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; })[Line(
			   Kit, ETextStyle::Data, TAttribute<FText>::CreateLambda([this]() { return LockName; }), Color::Light())]] +
		   SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SBox).Visibility_Lambda(
			   [this]() { return bLockHint ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })[Line(
			   Kit, ETextStyle::Label, TAttribute<FText>::CreateLambda([this]() { return LockHint; }), Color::Cream())]];
}

float FCenizaHud::GetNoticeTop() const
{
	/** Where the messages start with nothing above them in the middle. */
	constexpr float FreeTop = 150.0f;
	if (!ObjectiveBox.IsValid() || ObjectiveBox->GetVisibility() == EVisibility::Collapsed)
	{
		return FreeTop;
	}
	// Where the middle reaches under what to do next, as wide as that is now, the messages go below it.
	const FVector2D Objective = ObjectiveBox->GetDesiredSize();
	const bool bUnder = (Screen.X + NoticeWidth) * 0.5f > Screen.X - Metric::SafeSide - Objective.X;
	return bUnder ? FMath::Max(FreeTop, Edge.Top + static_cast<float>(Objective.Y)) : FreeTop;
}
