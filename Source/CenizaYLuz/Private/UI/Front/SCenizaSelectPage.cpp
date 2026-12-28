#include "SCenizaSelectPage.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"

#include "CenizaTextSubsystem.h"

#include "../../CenizaMenuStage.h"
#include "../Kit/SCenizaActionBar.h"
#include "../Kit/SCenizaVeil.h"
#include "SCenizaTwinItem.h"

using namespace CenizaUi;
using Ceniza::EUiCommand;
using Ceniza::SelectTwinCount;

namespace
{
	/** The veil of the title fades to the sides and downwards; upwards it reaches the edge of the screen. */
	constexpr float TitleFadeSide = 176.0f;
	constexpr float TitleFadeBottom = 56.0f;
	constexpr float TitleVeilOpacity = 0.72f;
	/** The veil of the bottom right corner fades in over this much, to the side and upwards. */
	constexpr float BarFadeSide = 96.0f;
	constexpr float BarFadeTop = 40.0f;
	/** The three hints hold on one line at any text size. */
	constexpr float BarLineWidth = 1200.0f;
	/** Narrowest and widest room of a twin and its words. */
	constexpr float MinItemWidth = 440.0f;
	constexpr float MaxItemWidth = 880.0f;
	/** A little more than the text needs, so it is not wrapped by a hair. */
	constexpr float ItemSlack = 8.0f;
	/** Between the feet of the twin that came forward and its name, and over the head. */
	constexpr float NameGap = 8.0f;
	constexpr float HeadRoom = 16.0f;
	/** Places used when there is no scene to look at: shares of the screen. */
	constexpr float FallbackX[SelectTwinCount] = {0.3f, 0.7f};
	constexpr float FallbackHead = 0.2f;
	constexpr float FallbackFeet = 0.72f;

	FText SelectText(const FCenizaKit& Kit, const FString& Key)
	{
		return Kit.Texts.IsValid() ? Kit.Texts->Get(FName(*Key)) : FText::FromString(Key);
	}

	FString TwinKey(int32 Twin, const TCHAR* Field)
	{
		return FString::Printf(TEXT("Character.%s.%s"), *ACenizaMenuStage::GetTwinId(Twin).ToString(), Field);
	}
} // namespace

void SCenizaSelectPage::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	OnLeaveScreen = InArgs._OnBack;
	SCenizaPage::Construct(SCenizaPage::FArguments().OnBack(InArgs._OnBack), InKit);
	Stage = InArgs._Stage;
	Player = InArgs._Player;
	OnChosen = InArgs._OnChosen;

	// Wide enough for the longest line of character to hold in one line, if it can.
	float Longest = 0.0f;
	for (int32 Twin = 0; Twin < SelectTwinCount; ++Twin)
	{
		Longest = FMath::Max(Longest, CenizaKit::MeasureWidth(Kit, ETextStyle::Body, SelectText(Kit, TwinKey(Twin, TEXT("Tagline")))));
	}
	ItemWidth = FMath::Clamp(FMath::CeilToFloat(Longest) + SCenizaTwinItem::GetWordsMargin() + ItemSlack, MinItemWidth, MaxItemWidth);

	const TSharedRef<SOverlay> Layers = SNew(SOverlay);
	for (int32 Twin = 0; Twin < SelectTwinCount; ++Twin)
	{
		Layers->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Top)[MakeTwin(Twin)];
	}
	Layers->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Top)[MakeTitle()];
	Layers->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)[MakeFoot()];
	SetPageContent(Layers);
}

TSharedRef<SWidget> SCenizaSelectPage::MakeTitle()
{
	const auto Line = [this](ETextStyle Style, const TCHAR* Key)
	{
		const TSharedRef<STextBlock> Block = CenizaKit::Text(Kit, Style, SelectText(Kit, Key), Color::Cream(), true);
		Block->SetAutoWrapText(false);
		return Block;
	};
	const TSharedRef<SWidget> Words =
		SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Line(ETextStyle::Title, TEXT("Select.Title"))] +
		SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Line(ETextStyle::Label, TEXT("Select.SameControls"))];
	HeadWords = Words;
	const TSharedRef<SWidget> Built =
		SNew(SCenizaVeil)
			.Fade(FMargin(TitleFadeSide, 0.0f, TitleFadeSide, TitleFadeBottom))
			.Opacity(TitleVeilOpacity)[SNew(SBox).Padding(FMargin(0.0f, Metric::SafeTop - Metric::VeilPadding, 0.0f, 0.0f))[Words]];
	Built->SetVisibility(EVisibility::HitTestInvisible);
	return Built;
}

TSharedRef<SWidget> SCenizaSelectPage::MakeFoot()
{
	const TArray<FCenizaBarAction> Actions = {
		{ECenizaPrompt::Confirm, SelectText(Kit, TEXT("Select.Choose")),
			FSimpleDelegate::CreateSP(this, &SCenizaSelectPage::ConfirmFocused)},
		{ECenizaPrompt::Turn, SelectText(Kit, TEXT("Select.Rotate")),
			FSimpleDelegate::CreateSPLambda(this, [this]() { Turn(-Ceniza::SelectClickTurnDegrees); })},
		{ECenizaPrompt::Back, SelectText(Kit, TEXT("Select.Back")), OnLeaveScreen},
	};
	const TSharedRef<SWidget> Bar = MakeActionBar(Actions, BarLineWidth);
	FootWords = Bar;
	// The veil pads what it holds by VeilPadding: the rest of the safe margin goes here.
	const TSharedRef<SWidget> Built = SNew(SCenizaVeil)
										  .Fade(FMargin(BarFadeSide, BarFadeTop, 0.0f, 0.0f))[SNew(SBox).Padding(FMargin(0.0f, 0.0f,
											  Metric::SafeSide - Metric::VeilPadding, Metric::SafeTop - Metric::VeilPadding))[Bar]];
	Foot = Built;
	return Built;
}

TSharedRef<SWidget> SCenizaSelectPage::MakeTwin(int32 Twin)
{
	const TSharedRef<SCenizaTwinItem> Item =
		SNew(SCenizaTwinItem, Kit)
			.Name(SelectText(Kit, TwinKey(Twin, TEXT("Name"))))
			.Epithet(SelectText(Kit, TwinKey(Twin, TEXT("Epithet"))))
			.Tagline(SelectText(Kit, TwinKey(Twin, TEXT("Tagline"))))
			.Width(ItemWidth)
			.Current_Lambda(
				[this, Twin]()
				{
					const Ceniza::FSelectScene* Selection = GetSelection();
					return Selection ? Selection->GetFocus() == Twin : Items[Twin]->HasKeyboardFocus();
				})
			.ModelHeight_Lambda([this, Twin]() { return ModelHeight[Twin]; })
			.OnPressed(FSimpleDelegate::CreateSPLambda(this, [this, Twin]() { OnChosen.ExecuteIfBound(Twin); }))
			.OnDragged(
				SCenizaTwinItem::FOnDragged::CreateSPLambda(this, [this](float Pixels) { Turn(-Pixels * Ceniza::SelectDragDegrees); }));
	Item->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda(
		[this, Twin]() { return TOptional<FSlateRenderTransform>(FSlateRenderTransform(ItemAt[Twin])); }));
	Item->OnItemFocused = SCenizaFocusable::FOnFocusedItem::CreateSPLambda(this,
		[this, Twin](const TSharedRef<SCenizaFocusable>&)
		{
			if (Ceniza::FSelectScene* Selection = GetSelection())
			{
				Selection->Focus(Twin);
			}
		});
	Items[Twin] = Item;
	AddItem(Item, Twin);
	if (Twin == 0)
	{
		SetInitialItem(Item);
	}
	return Item;
}

Ceniza::FSelectScene* SCenizaSelectPage::GetSelection() const
{
	ACenizaMenuStage* Scene = Stage.Get();
	return Scene ? Scene->GetSelection() : nullptr;
}

void SCenizaSelectPage::Turn(double Degrees)
{
	if (Ceniza::FSelectScene* Selection = GetSelection())
	{
		Selection->Turn(Degrees);
	}
}

void SCenizaSelectPage::Place(const FGeometry& AllottedGeometry)
{
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	// Where a share of the game's view falls on this page, which is centred on wide screens.
	const TSharedPtr<SViewport> View = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetGameViewportWidget() : nullptr;
	const auto ToPage = [&AllottedGeometry, &View, &Size](const FVector2D& Share)
	{
		if (!View.IsValid())
		{
			return FVector2f(Share) * Size;
		}
		const FGeometry& Screen = View->GetTickSpaceGeometry();
		return FVector2f(AllottedGeometry.AbsoluteToLocal(Screen.LocalToAbsolute(Share * Screen.GetLocalSize())));
	};

	FVector2f Heads[SelectTwinCount];
	float LowestFeet = 0.0f;
	for (int32 Twin = 0; Twin < SelectTwinCount; ++Twin)
	{
		FCenizaTwinOnScreen Seen;
		const bool bSeen = Stage.IsValid() && Player.IsValid() && Stage->GetTwinOnScreen(*Player, Twin, Seen);
		Heads[Twin] = bSeen ? ToPage(Seen.Head) : FVector2f(FallbackX[Twin], FallbackHead) * Size;
		LowestFeet = FMath::Max(LowestFeet, bSeen ? ToPage(Seen.ForwardFeet).Y : FallbackFeet * Size.Y);
		WordsHeight = FMath::Max(WordsHeight, Items[Twin]->GetWordsHeight());
	}

	// Under the feet, but the words never go off the screen or onto the action bar: large text climbs over the feet instead.
	// Their veils may lie on each other.
	const float FootHeight = Foot.IsValid() ? static_cast<float>(Foot->GetDesiredSize().Y) : 0.0f;
	const float BarTop = Size.Y - FootHeight + BarFadeTop + Metric::VeilPadding;
	const float Highest = BarTop - (WordsHeight - SCenizaTwinItem::GetWordsOutset());
	const float WordsTop = FMath::Min(LowestFeet + NameGap - SCenizaTwinItem::GetWordsInset(), Highest);
	for (int32 Twin = 0; Twin < SelectTwinCount; ++Twin)
	{
		const float Top = Heads[Twin].Y - HeadRoom;
		const float Left = FMath::Clamp(Heads[Twin].X - ItemWidth * 0.5f, 0.0f, FMath::Max(0.0f, Size.X - ItemWidth));
		ItemAt[Twin] = FVector2f(Left, Top);
		ModelHeight[Twin] = FMath::Max(0.0f, WordsTop - Top);
	}
}

void SCenizaSelectPage::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCenizaPage::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	Place(AllottedGeometry);

	// A window in the background never gets the release of a key.
	if (!FSlateApplication::Get().IsActive())
	{
		bTurningLeft = bTurningRight = false;
		Stick = 0.0f;
	}
	const float Push = (bTurningLeft ? 1.0f : 0.0f) - (bTurningRight ? 1.0f : 0.0f) - Stick;
	if (Push != 0.0f)
	{
		Turn(FMath::Clamp(Push, -1.0f, 1.0f) * Ceniza::SelectTurnSpeed * InDeltaTime);
	}
}

void SCenizaSelectPage::Handle(EUiCommand Command)
{
	if (bLeaving)
	{
		if (Ceniza::FSelectScene* Selection = GetSelection())
		{
			Selection->Skip();
		}
		return;
	}
	if (Command == EUiCommand::TabPrevious || Command == EUiCommand::TabNext)
	{
		(Command == EUiCommand::TabPrevious ? bTurningLeft : bTurningRight) = true;
		return;
	}
	SCenizaPage::Handle(Command);
}

void SCenizaSelectPage::HandleRelease(EUiCommand Command)
{
	if (Command == EUiCommand::TabPrevious)
	{
		bTurningLeft = false;
	}
	else if (Command == EUiCommand::TabNext)
	{
		bTurningRight = false;
	}
}

void SCenizaSelectPage::HandleLook(float Value)
{
	Stick = bLeaving ? 0.0f : Value;
}

void SCenizaSelectPage::SetCovered(bool bCovered)
{
	SCenizaPage::SetCovered(bCovered);
	bTurningLeft = bTurningRight = false;
	Stick = 0.0f;
	if (Foot.IsValid())
	{
		Foot->SetVisibility(bCovered ? EVisibility::Hidden : EVisibility::SelfHitTestInvisible);
	}
}

void SCenizaSelectPage::Leave()
{
	bLeaving = true;
	bTurningLeft = bTurningRight = false;
	Stick = 0.0f;
	for (const TSharedPtr<SCenizaTwinItem>& Item : Items)
	{
		Item->SetVisibility(EVisibility::HitTestInvisible);
	}
	if (Foot.IsValid())
	{
		Foot->SetVisibility(EVisibility::Hidden);
	}
	if (Ceniza::FSelectScene* Selection = GetSelection())
	{
		Selection->Confirm();
	}
}

FReply SCenizaSelectPage::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bLeaving)
	{
		Handle(EUiCommand::Confirm);
	}
	return SCenizaPage::OnMouseButtonDown(MyGeometry, MouseEvent);
}

void SCenizaSelectPage::ConfirmFocused()
{
	Handle(EUiCommand::Confirm);
	ReleaseConfirm();
}

#if !UE_BUILD_SHIPPING
void SCenizaSelectPage::DebugFocus(int32 Twin)
{
	if (Twin >= 0 && Twin < SelectTwinCount && Items[Twin].IsValid())
	{
		FSlateApplication::Get().SetKeyboardFocus(Items[Twin], EFocusCause::SetDirectly);
	}
}

void SCenizaSelectPage::DebugSwitch(int32 Times, double Seconds)
{
	const TSharedRef<int32> Done = MakeShared<int32>(0);
	RegisterActiveTimer(static_cast<float>(Seconds), FWidgetActiveTimerDelegate::CreateSPLambda(this,
														 [this, Done, Times](double, float)
														 {
															 ++*Done;
															 DebugFocus(*Done % 2);
															 UE_LOG(LogTemp, Log, TEXT("CAPTURE selection change %d."), *Done);
															 return *Done < Times ? EActiveTimerReturnType::Continue
																				  : EActiveTimerReturnType::Stop;
														 }));
}

void SCenizaSelectPage::DebugHideWords()
{
	for (const TSharedPtr<SCenizaTwinItem>& Item : Items)
	{
		Item->DebugHideWords();
	}
	for (const TSharedPtr<SWidget>& Words : {HeadWords, FootWords})
	{
		if (Words.IsValid())
		{
			Words->SetRenderOpacity(0.0f);
		}
	}
}
#endif
