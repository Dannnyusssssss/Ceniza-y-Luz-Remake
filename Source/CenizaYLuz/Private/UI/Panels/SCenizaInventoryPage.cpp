#include "SCenizaInventoryPage.h"

#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "CenizaPanelRules.h"
#include "CenizaTextSubsystem.h"

#include "../Kit/SCenizaActionBar.h"
#include "../Kit/SCenizaArt.h"
#include "../Kit/SCenizaList.h"
#include "../Kit/SCenizaRowButton.h"
#include "../Kit/SCenizaThread.h"
#include "CenizaPanelParts.h"
#include "SCenizaItemCell.h"

using namespace CenizaUi;
using Ceniza::EConfirmHint;
using Ceniza::EUiCommand;

namespace
{
	constexpr int32 TabCount = 3;
	/** Room around the grid for the larger focused cell. */
	constexpr float GridMargin = 8.0f;

	FText Said(const FCenizaKit& Kit, const TCHAR* Key)
	{
		const UCenizaTextSubsystem* Texts = Kit.Texts.Get();
		return Texts ? Texts->Get(FName(Key)) : FText::GetEmpty();
	}
} // namespace

void SCenizaInventoryPage::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	SCenizaPage::Construct(SCenizaPage::FArguments().OnBack(InArgs._OnBack), InKit);
	OnCell = InArgs._OnCell;
	OnFocusCell = InArgs._OnFocusCell;
	OnTab = InArgs._OnTab;
	OnLeave = InArgs._OnBack;
	OnKey = InArgs._OnKey;
}

void SCenizaInventoryPage::Refresh(const FCenizaBagPageView& InView)
{
	ResetItems();
	Cells.Reset();
	View = InView;
	Columns = Ceniza::GetGridColumns(Kit.TextSize);
	Detail = SNew(SBox);
	const TSharedRef<SWidget> DetailArea = Num() == 0 ? SNullWidget::NullWidget : TSharedRef<SWidget>(Detail.ToSharedRef());

	const TSharedRef<SWidget> Header = MakeHeader();
	const TSharedRef<SWidget> Grid = MakeGrid();
	const TArray<FCenizaBarAction> Actions = {
		{ECenizaPrompt::Confirm, Said(Kit, TEXT("ActionBar.Confirm")),
			FSimpleDelegate::CreateSP(this, &SCenizaInventoryPage::ConfirmFocused)},
		{ECenizaPrompt::Tabs, Said(Kit, TEXT("ActionBar.Tabs")), FSimpleDelegate::CreateSP(this, &SCenizaInventoryPage::NextTab)},
		{ECenizaPrompt::Back, Said(Kit, TEXT("Select.Back")), OnLeave},
	};
	SetPageContent(CenizaPanelParts::Frame(Header, Grid, DetailArea, MakeActionBar(Actions, CenizaPanelParts::BarWidth)));
	ShowDetail(FMath::Clamp(View.Focus, 0, FMath::Max(Num() - 1, 0)));
	FocusInitial();
}

TSharedRef<SWidget> SCenizaInventoryPage::MakeHeader()
{
	return SNew(SHorizontalBox) +
		   SHorizontalBox::Slot().AutoWidth().VAlign(
			   VAlign_Center)[CenizaPanelParts::Line(Kit, ETextStyle::Title, Said(Kit, TEXT("Inventory.Title")), Color::Cream())] +
		   SHorizontalBox::Slot()
			   .FillWidth(1.0f)
			   .VAlign(VAlign_Center)
			   .HAlign(HAlign_Center)[SNew(SCenizaTabStrip, Kit)
					   .Tabs({Said(Kit, TEXT("Inventory.Tab.Gear")), Said(Kit, TEXT("Inventory.Tab.Things")),
						   Said(Kit, TEXT("Inventory.Tab.Keys"))})
					   .Index(View.Tab)
					   .OnChosen(SCenizaTabStrip::FOnTab::CreateLambda([Choose = OnTab](int32 Index) { Choose.ExecuteIfBound(Index); }))] +
		   SHorizontalBox::Slot().AutoWidth().VAlign(
			   VAlign_Center)[SNew(SVerticalBox) +
							  SVerticalBox::Slot().AutoHeight().HAlign(
								  HAlign_Right)[SNew(SCenizaBalance, Kit).From(View.Sparks).Value(View.Sparks)] +
							  SVerticalBox::Slot().AutoHeight().HAlign(
								  HAlign_Right)[CenizaPanelParts::Line(Kit, ETextStyle::Label, View.Hearts, Color::Mist())]];
}

TSharedRef<SWidget> SCenizaInventoryPage::MakeGrid()
{
	// The panel's inside, less the list's scroll bar and the margin of the grid.
	const float Inside =
		CenizaPanelParts::ListWidth - 2.0f * Metric::PanelPadding - Metric::ScrollBarWidth - Metric::ScrollBarSpacing - 2.0f * GridMargin;
	const float CellWidth = FMath::FloorToFloat((Inside - (Columns - 1) * Metric::SmallGap) / Columns);

	const TSharedRef<SCenizaList> List = SNew(SCenizaList);
	// The slots come first, at the head of the list: their items are before the ones of the grid, and with large text they
	// scroll away instead of leaving the grid no room.
	AddSlots(List, Inside);
	TSharedPtr<SHorizontalBox> Row;
	for (int32 Index = 0; Index < View.Items.Num(); ++Index)
	{
		if (Index % Columns == 0)
		{
			Row = SNew(SHorizontalBox);
			List->Add(Row.ToSharedRef(), FMargin(GridMargin, GridMargin, 0.0f, Metric::SmallGap - GridMargin));
		}
		const FCenizaBagItemView& Item = View.Items[Index];
		const TSharedRef<SCenizaItemCell> Cell =
			SNew(SCenizaItemCell, Kit)
				.Art(Item.Art)
				.Caption(Item.Caption)
				.Width(CellWidth)
				.Equipped(Item.bEquipped)
				.OnPressed(FSimpleDelegate::CreateSP(this, &SCenizaInventoryPage::PressCell, View.Slots.Num() + Index));
		Row->AddSlot().AutoWidth().Padding(0.0f, 0.0f, Metric::SmallGap, 0.0f)[Cell];
		List->Show(Cell);
		const EConfirmHint Hint = Item.Action != Ceniza::EGearAction::None
									  ? Ceniza::GetGearConfirmHint(Item.Action)
									  : Ceniza::GetBagConfirmHint(Index, View.Items.Num(), Item.bCanDrink);
		Take(Cell, View.Slots.Num() + Index, Hint);
	}
	if (View.Items.IsEmpty())
	{
		List->Add(CenizaKit::Paragraph(Kit, ETextStyle::Body, View.Empty, Color::Cream()), FMargin(Metric::MarkGutter, Metric::SmallGap));
	}
	SetColumnList(0, List);

	const TSharedRef<SCenizaRowButton> Close =
		SNew(SCenizaRowButton, Kit).Label(Said(Kit, TEXT("Inventory.Close"))).Card(true).OnPressed(OnLeave);
	Close->OnFocusArrived = FSimpleDelegate::CreateSP(this, &SCenizaInventoryPage::FocusCell, Num());
	Close->SetConfirmHint(CenizaPanelParts::HintText(Kit, EConfirmHint::Confirm));
	AddItem(Close);
	Leave = Close;
	if (View.Focus >= Num())
	{
		SetInitialItem(Close);
	}
	return SNew(SVerticalBox) + SVerticalBox::Slot().FillHeight(1.0f)[List] +
		   SVerticalBox::Slot().AutoHeight().Padding(0.0f, Metric::SmallGap, 0.0f, 0.0f)[Close];
}

void SCenizaInventoryPage::AddSlots(const TSharedRef<SCenizaList>& List, float Inside)
{
	if (View.Slots.IsEmpty())
	{
		return;
	}
	const float Width = FMath::FloorToFloat((Inside - (View.Slots.Num() - 1) * Metric::SmallGap) / View.Slots.Num());
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < View.Slots.Num(); ++Index)
	{
		const FCenizaBagSlotView& Slot = View.Slots[Index];
		const TSharedRef<SCenizaItemCell> Cell = SNew(SCenizaItemCell, Kit)
													 .Art(Slot.Item.Art)
													 .Heading(Slot.Heading)
													 .Caption(Slot.Holds)
													 .Width(Width)
													 .Empty(Slot.bEmpty)
													 .OnPressed(FSimpleDelegate::CreateSP(this, &SCenizaInventoryPage::PressCell, Index));
		Row->AddSlot().AutoWidth().Padding(0.0f, 0.0f, Metric::SmallGap, 0.0f)[Cell];
		List->Show(Cell);
		Take(Cell, Index, Ceniza::GetGearConfirmHint(Slot.Item.Action));
	}
	List->Add(CenizaKit::Text(Kit, ETextStyle::Label, View.SlotsHeading, Color::Mist()), FMargin(GridMargin, 0.0f, 0.0f, Metric::SmallGap));
	List->Add(Row, FMargin(GridMargin, 0.0f, 0.0f, 0.0f));
	List->Add(SNew(SCenizaThread), FMargin(GridMargin, Metric::SmallGap, GridMargin, 0.0f));
}

void SCenizaInventoryPage::Take(const TSharedRef<SCenizaFocusable>& Cell, int32 Index, EConfirmHint Hint)
{
	Cell->OnFocusArrived = FSimpleDelegate::CreateSP(this, &SCenizaInventoryPage::FocusCell, Index);
	Cell->SetConfirmHint(CenizaPanelParts::HintText(Kit, Hint));
	AddItem(Cell);
	Cells.Add(Cell);
	if (Index == View.Focus)
	{
		SetInitialItem(Cell);
	}
}

const FCenizaBagItemView* SCenizaInventoryPage::Find(int32 Index) const
{
	if (View.Slots.IsValidIndex(Index))
	{
		return &View.Slots[Index].Item;
	}
	const int32 Cell = Index - View.Slots.Num();
	return View.Items.IsValidIndex(Cell) ? &View.Items[Cell] : nullptr;
}

void SCenizaInventoryPage::FocusCell(int32 Index)
{
	View.Focus = Index;
	OnFocusCell.ExecuteIfBound(Index);
	// On the way out the last cell stays described.
	if (Find(Index))
	{
		ShowDetail(Index);
	}
}

void SCenizaInventoryPage::ShowDetail(int32 Index)
{
	const FCenizaBagItemView* Found = Find(Index);
	if (!Detail.IsValid() || !Found)
	{
		return;
	}
	const FCenizaBagItemView& Item = *Found;
	const bool bNoDrawing = View.Slots.IsValidIndex(Index) && View.Slots[Index].bEmpty;
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	const TSharedRef<SWidget> Drawing =
		bNoDrawing ? SNullWidget::NullWidget : TSharedRef<SWidget>(SNew(SCenizaArt).Art(Item.Art).Side(CenizaPanelParts::DetailArt));
	Box->AddSlot().AutoHeight()[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Drawing] +
								SHorizontalBox::Slot()
									.FillWidth(1.0f)
									.VAlign(VAlign_Center)
									.Padding(bNoDrawing ? 0.0f : Metric::Gap, 0.0f, 0.0f,
										0.0f)[CenizaKit::Text(Kit, ETextStyle::Button, Item.Name, Color::Cream())]];
	Box->AddSlot().AutoHeight().Padding(0.0f, Metric::SmallGap)[SNew(SCenizaThread)];
	Box->AddSlot().AutoHeight()[CenizaKit::Paragraph(Kit, ETextStyle::Body, Item.Description, Color::Cream())];
	if (!Item.Extra.IsEmpty())
	{
		Box->AddSlot().AutoHeight().Padding(
			0.0f, Metric::Gap, 0.0f, 0.0f)[CenizaKit::Text(Kit, ETextStyle::Data, Item.Extra, Color::Mist())];
	}
	if (!View.Feedback.IsEmpty())
	{
		Box->AddSlot().AutoHeight().Padding(
			0.0f, Metric::SmallGap, 0.0f, 0.0f)[CenizaKit::Paragraph(Kit, ETextStyle::Data, View.Feedback, Color::Good())];
	}
	Detail->SetContent(Box);
}

void SCenizaInventoryPage::PressCell(int32 Index)
{
	OnCell.ExecuteIfBound(Index);
}

void SCenizaInventoryPage::ConfirmFocused()
{
	Handle(EUiCommand::Confirm);
	ReleaseConfirm();
}

void SCenizaInventoryPage::NextTab()
{
	OnTab.ExecuteIfBound((View.Tab + 1) % TabCount);
}

void SCenizaInventoryPage::Handle(EUiCommand Command)
{
	if (Command == EUiCommand::TabNext || Command == EUiCommand::TabPrevious)
	{
		const int32 Step = Command == EUiCommand::TabNext ? 1 : TabCount - 1;
		OnTab.ExecuteIfBound((View.Tab + Step) % TabCount);
		return;
	}
	const bool bAcross = Command == EUiCommand::Left || Command == EUiCommand::Right;
	const bool bDown = Command == EUiCommand::Up || Command == EUiCommand::Down;
	if ((bAcross || bDown) && !Cells.IsEmpty())
	{
		EnsureFocus();
		const auto Focus = [](const TWeakPtr<SCenizaFocusable>& Item)
		{ FSlateApplication::Get().SetKeyboardFocus(Item.Pin(), EFocusCause::SetDirectly); };
		int32 Current = Cells.IndexOfByPredicate(
			[](const TWeakPtr<SCenizaFocusable>& Cell) { return Cell.IsValid() && Cell.Pin()->HasKeyboardFocus(); });
		// On the way out, which is past the last cell.
		Current = Current == INDEX_NONE ? Cells.Num() : Current;
		const int32 Across = bAcross ? (Command == EUiCommand::Left ? -1 : 1) : 0;
		const int32 Down = bDown ? (Command == EUiCommand::Up ? -1 : 1) : 0;
		const int32 Next = Ceniza::StepGear(Current, View.Slots.Num(), View.Items.Num(), Columns, Across, Down);
		Focus(Cells.IsValidIndex(Next) ? Cells[Next] : Leave);
		return;
	}
	SCenizaPage::Handle(Command);
}

bool SCenizaInventoryPage::HandleKey(const FKeyEvent& Event)
{
	return !Event.IsRepeat() && OnKey.IsBound() && OnKey.Execute(Event.GetKey());
}
