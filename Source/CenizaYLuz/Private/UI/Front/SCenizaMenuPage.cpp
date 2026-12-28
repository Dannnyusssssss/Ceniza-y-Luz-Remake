#include "SCenizaMenuPage.h"

#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#include "CenizaTextSubsystem.h"

#include "../Kit/CenizaUiArt.h"
#include "../Kit/SCenizaActionBar.h"
#include "../Kit/SCenizaList.h"
#include "../Kit/SCenizaRowButton.h"
#include "../Kit/SCenizaVeil.h"

using namespace CenizaUi;

namespace
{
	/** Where the words of a focused row start: what belongs to a row lines up with them. */
	constexpr float RowTextInset = Metric::MarkGutter + Metric::RowPaddingX + Metric::FocusShift;
	/** The veil of the bottom right corner fades in over this much, to the side and upwards. */
	constexpr float FootFadeSide = 96.0f;
	constexpr float FootFadeTop = 64.0f;

	FText MenuText(const FCenizaKit& Kit, const TCHAR* Key)
	{
		return Kit.Texts.IsValid() ? Kit.Texts->Get(FName(Key)) : FText::FromString(Key);
	}
} // namespace

void SCenizaMenuPage::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	SCenizaPage::Construct(SCenizaPage::FArguments(), InKit);
	OnChosen = InArgs._OnChosen;
	const FCenizaMenuView& View = InArgs._View;
	Initial = View.Initial;
	if (Initial == ECenizaMenuItem::Default || (Initial == ECenizaMenuItem::Continue && View.Save == Ceniza::ESaveState::None))
	{
		Initial = View.Save == Ceniza::ESaveState::None ? ECenizaMenuItem::NewGame : ECenizaMenuItem::Continue;
	}

	const float SolidWidth = Metric::MenuVeilSolid - 2.0f * Metric::VeilPadding;
	SetPageContent(
		SNew(SOverlay) +
		// The veil of the column: solid behind every word, gone before the twins.
		SOverlay::Slot().HAlign(HAlign_Left)[SNew(SCenizaVeil)
				.Fade(FMargin(0.0f, 0.0f, Metric::MenuVeilEnd - Metric::MenuVeilSolid, 0.0f))[SNew(SBox).WidthOverride(SolidWidth)]] +
		SOverlay::Slot()
			.HAlign(HAlign_Left)
			.Padding(Metric::SafeSide, Metric::SafeTop)[SNew(SBox).WidthOverride(Metric::MenuColumnWidth)[MakeColumn(View)]] +
		SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)[MakeFoot(View)]);
}

TSharedRef<SCenizaRowButton> SCenizaMenuPage::AddChoice(
	const TSharedRef<SCenizaList>& List, ECenizaMenuItem Item, const TCHAR* Key, bool bUnavailable)
{
	const TSharedRef<SCenizaRowButton> Row = SNew(SCenizaRowButton, Kit)
												 .Label(MenuText(Kit, Key))
												 .Unavailable(bUnavailable)
												 .OverScene(true)
												 .OnPressed_Lambda([this, Item]() { OnChosen.ExecuteIfBound(Item); });
	AddItem(Row);
	List->AddItem(Row, FMargin(0.0f, 0.0f, 0.0f, Metric::SmallGap));
	if (Item == Initial)
	{
		SetInitialItem(Row);
	}
	return Row;
}

void SCenizaMenuPage::AddSummary(const TSharedRef<SCenizaList>& List, const TArray<FText>& Lines)
{
	if (Lines.IsEmpty())
	{
		return;
	}
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	for (const FText& Line : Lines)
	{
		Box->AddSlot().AutoHeight()[CenizaKit::Text(Kit, ETextStyle::Label, Line, Color::Cream(), true)];
	}
	Box->SetVisibility(EVisibility::HitTestInvisible);
	List->Add(Box, FMargin(RowTextInset, 0.0f, Metric::RowPaddingX, Metric::SmallGap));
}

TSharedRef<SWidget> SCenizaMenuPage::MakeHint(const TSharedRef<SCenizaRowButton>& Row, const FText& Words) const
{
	const TSharedRef<STextBlock> Line = CenizaKit::Text(Kit, ETextStyle::Label, Words, Color::Cream(), true);
	const TWeakPtr<SCenizaRowButton> Owner = Row;
	Line->SetVisibility(TAttribute<EVisibility>::CreateLambda(
		[Owner]()
		{
			const TSharedPtr<SCenizaRowButton> Pinned = Owner.Pin();
			// Collapsed: it keeps no room under the list, and the rows hang from the top, so none of them moves.
			return Pinned.IsValid() && Pinned->HasKeyboardFocus() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		}));
	return Line;
}

TSharedRef<SWidget> SCenizaMenuPage::MakeColumn(const FCenizaMenuView& View)
{
	const TSharedRef<SCenizaList> List = SNew(SCenizaList).OverScene(true);
	for (const FText& Notice : View.Notices)
	{
		List->Add(CenizaKit::Text(Kit, ETextStyle::Label, Notice, Color::Light(), true),
			FMargin(RowTextInset, 0.0f, Metric::RowPaddingX, Metric::Gap));
	}
	if (View.Save != Ceniza::ESaveState::None)
	{
		const bool bUnreadable = View.Save == Ceniza::ESaveState::Unreadable;
		AddChoice(List, ECenizaMenuItem::Continue, TEXT("Menu.Continue"), bUnreadable);
		AddSummary(List, View.Summary);
	}
	AddChoice(List, ECenizaMenuItem::NewGame, TEXT("Menu.NewGame"));
	const TSharedRef<SCenizaRowButton> Arena = AddChoice(List, ECenizaMenuItem::Arena, TEXT("Menu.Arena"));
	AddChoice(List, ECenizaMenuItem::Settings, TEXT("Menu.Settings"));
	AddChoice(List, ECenizaMenuItem::Credits, TEXT("Menu.Credits"));
	AddChoice(List, ECenizaMenuItem::Quit, TEXT("Menu.Quit"));
	SetColumnList(0, List);

	const float Height = LogoHeight(Kit.TextSize);
	const TSharedRef<SWidget> Built =
		SNew(SVerticalBox) +
		SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Left)
			.Padding(Metric::MarkGutter, 0.0f, 0.0f, Metric::Gap)[SNew(SBox)
					.WidthOverride(Height * Metric::LogoAspect)
					.HeightOverride(Height)[SNew(SImage).Image(CenizaUiArt::Brush(CenizaUiArt::EArt::Logo))]] +
		SVerticalBox::Slot().FillHeight(1.0f)[List] +
		SVerticalBox::Slot().AutoHeight().Padding(
			RowTextInset, Metric::SmallGap, Metric::RowPaddingX, 0.0f)[MakeHint(Arena, MenuText(Kit, TEXT("Menu.Arena.Hint")))];
	Column = Built;
	return Built;
}

TSharedRef<SWidget> SCenizaMenuPage::MakeFoot(const FCenizaMenuView& View)
{
	const TArray<FCenizaBarAction> Actions = {{ECenizaPrompt::Confirm, MenuText(Kit, TEXT("ActionBar.Confirm")),
		FSimpleDelegate::CreateSP(this, &SCenizaMenuPage::ConfirmFocused)}};
	const TSharedRef<STextBlock> Version = CenizaKit::Text(Kit, ETextStyle::Label, View.Version, Color::Cream(), true);
	Version->SetAutoWrapText(false);

	const TSharedRef<SWidget> Line =
		SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[MakeActionBar(Actions)] +
		// The bar has SmallGap over its hints, so their middle is half of it lower than the line's: the version goes there too.
		// A centred slot moves by the whole of its top padding.
		SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Metric::ActionGap, Metric::SmallGap * 0.5f, 0.0f, 0.0f)[Version];
	Foot = Line;
	// The veil pads what it holds by VeilPadding: the rest of the safe margin goes here.
	return SNew(SCenizaVeil)
		.Fade(FMargin(FootFadeSide, FootFadeTop, 0.0f, 0.0f))[SNew(SBox).Padding(
			FMargin(0.0f, 0.0f, Metric::SafeSide - Metric::VeilPadding, Metric::SafeTop - Metric::VeilPadding))[Line]];
}

void SCenizaMenuPage::SetCovered(bool bCovered)
{
	SCenizaPage::SetCovered(bCovered);
	if (Foot.IsValid())
	{
		Foot->SetVisibility(bCovered ? EVisibility::Hidden : EVisibility::SelfHitTestInvisible);
	}
}

void SCenizaMenuPage::ConfirmFocused()
{
	Handle(Ceniza::EUiCommand::Confirm);
	ReleaseConfirm();
}

#if !UE_BUILD_SHIPPING
void SCenizaMenuPage::DebugHideWords()
{
	for (const TSharedPtr<SWidget>& Part : {Column, Foot})
	{
		if (Part.IsValid())
		{
			Part->SetRenderOpacity(0.0f);
		}
	}
}
#endif
