#include "SCenizaPausePage.h"

#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#include "CenizaTextSubsystem.h"

#include "../Kit/CenizaUiArt.h"
#include "../Kit/SCenizaActionBar.h"
#include "../Kit/SCenizaArt.h"
#include "../Kit/SCenizaList.h"
#include "../Kit/SCenizaRowButton.h"
#include "../Kit/SCenizaVeil.h"

using namespace CenizaUi;

namespace
{
	/** Where the words of a focused row start: what stands around the rows lines up with them. */
	constexpr float TextInset = Metric::MarkGutter + Metric::RowPaddingX;
	/** The veil of the bottom right corner fades in over this much, to the side and upwards. */
	constexpr float FootFadeSide = 96.0f;
	constexpr float FootFadeTop = 64.0f;

	FText PauseText(const FCenizaKit& Kit, const TCHAR* Key)
	{
		return Kit.Texts.IsValid() ? Kit.Texts->Get(FName(Key)) : FText::FromString(Key);
	}
} // namespace

void SCenizaPausePage::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	SCenizaPage::Construct(SCenizaPage::FArguments().OnBack(FSimpleDelegate::CreateSP(this, &SCenizaPausePage::Resume)), InKit);
	OnChosen = InArgs._OnChosen;

	const float SolidWidth = Metric::MenuVeilSolid - 2.0f * Metric::VeilPadding;
	SetPageContent(
		SNew(SOverlay) +
		SOverlay::Slot().HAlign(HAlign_Left)[SNew(SCenizaVeil)
				.Fade(FMargin(0.0f, 0.0f, Metric::MenuVeilEnd - Metric::MenuVeilSolid, 0.0f))[SNew(SBox).WidthOverride(SolidWidth)]] +
		SOverlay::Slot()
			.HAlign(HAlign_Left)
			.Padding(Metric::SafeSide, Metric::SafeTop)[SNew(SBox).WidthOverride(Metric::MenuColumnWidth)[MakeColumn(InArgs._View)]] +
		SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)[MakeFoot()]);
}

void SCenizaPausePage::AddChoice(const TSharedRef<SCenizaList>& List, ECenizaPauseItem Item, const TCHAR* Key, ECenizaPauseItem Focused)
{
	const TSharedRef<SCenizaRowButton> Row = SNew(SCenizaRowButton, Kit)
												 .Label(PauseText(Kit, Key))
												 .OverScene(true)
												 .OnPressed_Lambda([this, Item]() { OnChosen.ExecuteIfBound(Item); });
	AddItem(Row);
	List->AddItem(Row, FMargin(0.0f, 0.0f, 0.0f, Metric::SmallGap));
	if (Item == Focused)
	{
		SetInitialItem(Row);
	}
}

TSharedRef<SWidget> SCenizaPausePage::MakeColumn(const FCenizaPauseView& View)
{
	const TSharedRef<SCenizaList> List = SNew(SCenizaList).OverScene(true);
	const auto Words = [this, &List](const FText& Text, ETextStyle Style, const FLinearColor& Color, float Below)
	{
		if (!Text.IsEmpty())
		{
			List->Add(CenizaKit::Text(Kit, Style, Text, Color, true), FMargin(TextInset, 0.0f, Metric::RowPaddingX, Below));
		}
	};
	Words(View.Zone, ETextStyle::Button, Color::Light(), Metric::SmallGap);
	Words(View.Objective, ETextStyle::Label, Color::Cream(), Metric::Gap);
	Words(View.Reason, ETextStyle::Label, Color::Light(), Metric::Gap);

	AddChoice(List, ECenizaPauseItem::Resume, TEXT("Pause.Resume"), View.Initial);
	if (View.bInventory)
	{
		AddChoice(List, ECenizaPauseItem::Inventory, TEXT("Pause.Inventory"), View.Initial);
	}
	AddChoice(List, ECenizaPauseItem::Controls, TEXT("Pause.Controls"), View.Initial);
	AddChoice(List, ECenizaPauseItem::Settings, TEXT("Pause.Settings"), View.Initial);
	AddChoice(List, ECenizaPauseItem::ToStart, TEXT("Pause.ToStart"), View.Initial);
	SetColumnList(0, List);

	return SNew(SVerticalBox) +
		   SVerticalBox::Slot().AutoHeight().Padding(TextInset, 0.0f, 0.0f,
			   Metric::SmallGap)[CenizaKit::Text(Kit, ETextStyle::Title, PauseText(Kit, TEXT("Pause.Title")), Color::Cream(), true)] +
		   SVerticalBox::Slot().FillHeight(1.0f)[List] +
		   SVerticalBox::Slot().AutoHeight().Padding(TextInset, Metric::SmallGap, Metric::RowPaddingX, 0.0f)[MakeStatus(View)];
}

TSharedRef<SWidget> SCenizaPausePage::MakeStatus(const FCenizaPauseView& View) const
{
	const TSharedRef<STextBlock> Name = CenizaKit::Text(Kit, ETextStyle::Label, View.Character, Color::Cream(), true);
	Name->SetAutoWrapText(false);
	const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
	Line->AddSlot().AutoWidth().VAlign(VAlign_Center)[Name];
	if (View.bAdventure && Kit.Texts.IsValid())
	{
		const TSharedRef<STextBlock> Sparks = CenizaKit::Text(Kit, ETextStyle::Label, Kit.Texts->Number(View.Sparks), Color::Cream(), true);
		Sparks->SetAutoWrapText(false);
		Line->AddSlot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(Metric::Gap, 0.0f, Metric::SmallGap, 0.0f)
				[SNew(SCenizaArt).Art(CenizaUiArt::EArt::Sparks).Side(TextPx(ETextStyle::Label, Kit.TextSize) * Metric::RowTextFactor)];
		Line->AddSlot().AutoWidth().VAlign(VAlign_Center)[Sparks];
	}
	return Line;
}

TSharedRef<SWidget> SCenizaPausePage::MakeFoot()
{
	const TArray<FCenizaBarAction> Actions = {
		{ECenizaPrompt::Confirm, PauseText(Kit, TEXT("ActionBar.Confirm")),
			FSimpleDelegate::CreateSP(this, &SCenizaPausePage::ConfirmFocused)},
		{ECenizaPrompt::Back, PauseText(Kit, TEXT("Pause.Resume")), FSimpleDelegate::CreateSP(this, &SCenizaPausePage::Resume)},
	};
	// The veil pads what it holds by VeilPadding: the rest of the safe margin goes here.
	const TSharedRef<SWidget> Built =
		SNew(SCenizaVeil)
			.Fade(FMargin(FootFadeSide, FootFadeTop, 0.0f, 0.0f))[SNew(SBox).Padding(FMargin(
				0.0f, 0.0f, Metric::SafeSide - Metric::VeilPadding, Metric::SafeTop - Metric::VeilPadding))[MakeActionBar(Actions)]];
	Foot = Built;
	return Built;
}

void SCenizaPausePage::SetCovered(bool bCovered)
{
	SCenizaPage::SetCovered(bCovered);
	if (Foot.IsValid())
	{
		Foot->SetVisibility(bCovered ? EVisibility::Hidden : EVisibility::SelfHitTestInvisible);
	}
}

void SCenizaPausePage::ConfirmFocused()
{
	Handle(Ceniza::EUiCommand::Confirm);
	ReleaseConfirm();
}

void SCenizaPausePage::Resume()
{
	OnChosen.ExecuteIfBound(ECenizaPauseItem::Resume);
}
