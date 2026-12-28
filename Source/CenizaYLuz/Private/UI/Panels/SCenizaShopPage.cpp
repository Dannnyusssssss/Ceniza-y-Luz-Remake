#include "SCenizaShopPage.h"

#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "CenizaTextSubsystem.h"

#include "../Kit/SCenizaActionBar.h"
#include "../Kit/SCenizaArt.h"
#include "../Kit/SCenizaList.h"
#include "../Kit/SCenizaRowButton.h"
#include "../Kit/SCenizaThread.h"
#include "CenizaPanelParts.h"

using namespace CenizaUi;

namespace
{
	constexpr int32 TabCount = 2;
	/** Grey tint of the drawing of what cannot be had. */
	constexpr float Greyed = 0.35f;

	FText Said(const FCenizaKit& Kit, const TCHAR* Key)
	{
		const UCenizaTextSubsystem* Texts = Kit.Texts.Get();
		return Texts ? Texts->Get(FName(Key)) : FText::GetEmpty();
	}
} // namespace

void SCenizaShopPage::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	SCenizaPage::Construct(SCenizaPage::FArguments().OnBack(InArgs._OnBack), InKit);
	OnRow = InArgs._OnRow;
	OnFocusRow = InArgs._OnFocusRow;
	OnTab = InArgs._OnTab;
	OnLeave = InArgs._OnBack;
}

void SCenizaShopPage::Refresh(const FCenizaShopPageView& InView)
{
	ResetItems();
	View = InView;
	Detail = SNew(SBox);
	const TSharedRef<SWidget> DetailArea = View.Rows.IsEmpty() ? SNullWidget::NullWidget : TSharedRef<SWidget>(Detail.ToSharedRef());

	const TSharedRef<SWidget> Header = MakeHeader();
	const TSharedRef<SWidget> List = MakeList();
	const TArray<FCenizaBarAction> Actions = {
		{ECenizaPrompt::Confirm, Said(Kit, TEXT("ActionBar.Confirm")), FSimpleDelegate::CreateSP(this, &SCenizaShopPage::ConfirmFocused)},
		{ECenizaPrompt::Tabs, Said(Kit, TEXT("ActionBar.Tabs")), FSimpleDelegate::CreateSP(this, &SCenizaShopPage::NextTab)},
		{ECenizaPrompt::Back, Said(Kit, TEXT("Select.Back")), OnLeave},
	};
	SetPageContent(CenizaPanelParts::Frame(Header, List, DetailArea, MakeActionBar(Actions, CenizaPanelParts::BarWidth)));
	ShowDetail(FMath::Clamp(View.Focus, 0, FMath::Max(View.Rows.Num() - 1, 0)));
	FocusInitial();
}

TSharedRef<SWidget> SCenizaShopPage::MakeHeader()
{
	return SNew(SHorizontalBox) +
		   SHorizontalBox::Slot().AutoWidth().VAlign(
			   VAlign_Center)[CenizaPanelParts::Line(Kit, ETextStyle::Title, Said(Kit, TEXT("Shop.Title")), Color::Cream())] +
		   SHorizontalBox::Slot()
			   .FillWidth(1.0f)
			   .VAlign(VAlign_Center)
			   .HAlign(HAlign_Center)[SNew(SCenizaTabStrip, Kit)
					   .Tabs({Said(Kit, TEXT("Shop.Buy")), Said(Kit, TEXT("Shop.Sell"))})
					   .Index(View.Tab)
					   .OnChosen(SCenizaTabStrip::FOnTab::CreateLambda([Choose = OnTab](int32 Index) { Choose.ExecuteIfBound(Index); }))] +
		   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SCenizaBalance, Kit).From(View.SparksBefore).Value(View.Sparks)];
}

TSharedRef<SWidget> SCenizaShopPage::MakeList()
{
	const TSharedRef<SCenizaList> List = SNew(SCenizaList);
	for (int32 Index = 0; Index < View.Rows.Num(); ++Index)
	{
		const TSharedRef<SCenizaFocusable> Row = MakeRow(Index);
		AddItem(Row);
		List->AddItem(Row, FMargin(0.0f, 0.0f, 0.0f, Metric::SmallGap));
		if (Index == View.Focus)
		{
			SetInitialItem(Row);
		}
	}
	if (View.Rows.IsEmpty())
	{
		List->Add(CenizaKit::Paragraph(Kit, ETextStyle::Body, View.Empty, Color::Cream()), FMargin(Metric::MarkGutter, Metric::SmallGap));
	}
	SetColumnList(0, List);

	const TSharedRef<SCenizaRowButton> Leave =
		SNew(SCenizaRowButton, Kit).Label(Said(Kit, TEXT("Shop.Close"))).Card(true).OnPressed(OnLeave);
	Leave->SetConfirmHint(CenizaPanelParts::HintText(Kit, GetHint(View.Rows.Num())));
	AddItem(Leave);
	if (View.Focus >= View.Rows.Num())
	{
		SetInitialItem(Leave);
	}
	Leave->OnFocusArrived = FSimpleDelegate::CreateSP(this, &SCenizaShopPage::FocusRow, View.Rows.Num());

	// Under the list there is room for a sentence at any text size: what the last deal did, or else the note of the tab.
	const bool bDealt = !View.Feedback.IsEmpty();
	const FText& Under = bDealt ? View.Feedback : View.Note;
	const TSharedRef<STextBlock> Note = CenizaKit::Text(Kit, ETextStyle::Label, Under, bDealt ? Color::Good() : Color::Mist());
	Note->SetVisibility(Under.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
	return SNew(SVerticalBox) + SVerticalBox::Slot().FillHeight(1.0f)[List] +
		   SVerticalBox::Slot().AutoHeight().Padding(Metric::MarkGutter, Metric::SmallGap, 0.0f, 0.0f)[Note] +
		   SVerticalBox::Slot().AutoHeight().Padding(0.0f, Metric::SmallGap, 0.0f, 0.0f)[Leave];
}

TSharedRef<SCenizaFocusable> SCenizaShopPage::MakeRow(int32 Index)
{
	const FCenizaShopRowView& Data = View.Rows[Index];
	const TSharedRef<SBox> PriceTag = SNew(SBox);
	const TSharedRef<SCenizaRowButton> Row = SNew(SCenizaRowButton, Kit)
												 .Label(Data.Name)
												 .Reason(Data.Reason)
												 .Unavailable(Data.bUnavailable)
												 .Card(true)
												 .OnPressed(FSimpleDelegate::CreateSP(this, &SCenizaShopPage::PressRow, Index))
												 .Leading()[SNew(SCenizaArt)
														 .Art(Data.Art)
														 .Side(CenizaPanelParts::RowArt)
														 .Tint(Color::Shade(Data.bUnavailable ? Greyed : 1.0f))
														 .Ring(CenizaPanelParts::RowRing)]
												 .Trailing()[PriceTag];
	Row->OnFocusArrived = FSimpleDelegate::CreateSP(this, &SCenizaShopPage::FocusRow, Index);
	Row->SetConfirmHint(CenizaPanelParts::HintText(Kit, GetHint(Index)));

	// The tag takes the row's text colour: dark on the light plate of the focus. A weak pointer: the row holds the tag.
	const TWeakPtr<SCenizaRowButton> Weak = Row;
	const auto RowColor = [Weak]()
	{
		const TSharedPtr<SCenizaRowButton> Pinned = Weak.Pin();
		return Pinned.IsValid() ? Pinned->GetTextColor().GetSpecifiedColor() : Color::Cream();
	};
	const TSharedRef<STextBlock> Words = CenizaPanelParts::Line(Kit, ETextStyle::Data, Data.Tag, Color::Cream());
	Words->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([RowColor]() { return FSlateColor(RowColor()); }));
	const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
	const float Side = TextPx(ETextStyle::Data, Kit.TextSize);
	if (!Data.bUnavailable)
	{
		const TSharedRef<SCenizaArt> Sign =
			Data.bShortOfSparks
				? SNew(SCenizaArt).Art(CenizaUiArt::EArt::Warning).Side(Side).Tint(TAttribute<FLinearColor>::CreateLambda(RowColor))
				: SNew(SCenizaArt).Art(CenizaUiArt::EArt::Sparks).Side(Side * Metric::RowTextFactor).Ring(CenizaPanelParts::RowRing);
		Line->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, Metric::SmallGap, 0.0f)[Sign];
	}
	Line->AddSlot().AutoWidth().VAlign(VAlign_Center)[Words];
	PriceTag->SetContent(Line);
	return Row;
}

Ceniza::EConfirmHint SCenizaShopPage::GetHint(int32 Index) const
{
	const bool bCanDeal = View.Rows.IsValidIndex(Index) && !View.Rows[Index].bUnavailable && !View.Rows[Index].bShortOfSparks;
	return Ceniza::GetShopConfirmHint(Index, View.Rows.Num(), View.Tab != 0, bCanDeal);
}

void SCenizaShopPage::FocusRow(int32 Index)
{
	View.Focus = Index;
	OnFocusRow.ExecuteIfBound(Index);
	// On the way out the last row stays described.
	if (View.Rows.IsValidIndex(Index))
	{
		ShowDetail(Index);
	}
}

void SCenizaShopPage::ShowDetail(int32 Index)
{
	if (!Detail.IsValid() || !View.Rows.IsValidIndex(Index))
	{
		return;
	}
	const FCenizaShopRowView& Data = View.Rows[Index];
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	Box->AddSlot()
		.AutoHeight()[SNew(SHorizontalBox) +
					  SHorizontalBox::Slot().AutoWidth().VAlign(
						  VAlign_Center)[SNew(SCenizaArt).Art(Data.Art).Side(CenizaPanelParts::DetailArt)] +
					  SHorizontalBox::Slot()
						  .FillWidth(1.0f)
						  .VAlign(VAlign_Center)
						  .Padding(Metric::Gap, 0.0f, 0.0f, 0.0f)[CenizaKit::Text(Kit, ETextStyle::Button, Data.Name, Color::Cream())]];
	Box->AddSlot().AutoHeight().Padding(0.0f, Metric::SmallGap)[SNew(SCenizaThread)];
	Box->AddSlot().AutoHeight()[CenizaKit::Paragraph(Kit, ETextStyle::Body, Data.Description, Color::Cream())];
	Box->AddSlot().AutoHeight().Padding(0.0f, Metric::Gap, 0.0f, 0.0f)[CenizaKit::Text(Kit, ETextStyle::Data, Data.Have, Color::Mist())];
	if (!Data.After.IsEmpty())
	{
		const TSharedRef<SWidget> After = Data.bShortOfSparks
											  ? CenizaPanelParts::Warning(Kit, ETextStyle::Data, Data.After, Color::Danger())
											  : TSharedRef<SWidget>(CenizaKit::Text(Kit, ETextStyle::Data, Data.After, Color::Cream()));
		Box->AddSlot().AutoHeight().Padding(0.0f, Metric::SmallGap, 0.0f, 0.0f)[After];
	}
	Detail->SetContent(Box);
}

void SCenizaShopPage::PressRow(int32 Index)
{
	OnRow.ExecuteIfBound(Index);
}

void SCenizaShopPage::ConfirmFocused()
{
	Handle(Ceniza::EUiCommand::Confirm);
	ReleaseConfirm();
}

void SCenizaShopPage::NextTab()
{
	OnTab.ExecuteIfBound((View.Tab + 1) % TabCount);
}

void SCenizaShopPage::Handle(Ceniza::EUiCommand Command)
{
	if (Command == Ceniza::EUiCommand::TabNext || Command == Ceniza::EUiCommand::TabPrevious)
	{
		const int32 Step = Command == Ceniza::EUiCommand::TabNext ? 1 : TabCount - 1;
		OnTab.ExecuteIfBound((View.Tab + Step) % TabCount);
		return;
	}
	SCenizaPage::Handle(Command);
}
