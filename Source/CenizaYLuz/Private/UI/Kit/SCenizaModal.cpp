#include "SCenizaModal.h"

#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#include "SCenizaActionBar.h"
#include "SCenizaList.h"
#include "SCenizaPanel.h"
#include "SCenizaRowButton.h"
#include "SCenizaSelector.h"
#include "SCenizaThread.h"
#include "SCenizaVeil.h"

using namespace CenizaUi;

void SCenizaModal::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	SCenizaPage::Construct(SCenizaPage::FArguments().OnBack(InArgs._OnBack), InKit);

	// A tall question (large text) scrolls inside the panel instead of shrinking.
	const TSharedRef<SCenizaList> Body = SNew(SCenizaList);
	const TArray<FCenizaModalChoice>& Choices = InArgs._Choices;
	Body->Add(CenizaKit::Text(Kit, ETextStyle::Button, InArgs._Title, Color::Cream()), FMargin(Metric::MarkGutter, 0.0f, 0.0f, 0.0f));
	Body->Add(SNew(SCenizaThread), FMargin(Metric::MarkGutter, Metric::SmallGap));
	if (!InArgs._Message.IsEmpty())
	{
		Body->Add(CenizaKit::Paragraph(Kit, ETextStyle::Body, InArgs._Message, Color::Cream()),
			FMargin(Metric::MarkGutter, 0.0f, 0.0f, Metric::Gap));
	}
	Selector = InArgs._Selector;
	if (Selector.IsValid())
	{
		AddItem(Selector.ToSharedRef());
		Body->AddItem(Selector.ToSharedRef(), FMargin(0.0f, 0.0f, 0.0f, Metric::SmallGap));
	}
	if (InArgs._Note.IsBound() || !InArgs._Note.Get().IsEmpty())
	{
		const TSharedRef<STextBlock> Note = CenizaKit::Text(Kit, ETextStyle::Data, FText::GetEmpty(), Color::Cream());
		Note->SetText(InArgs._Note);
		Body->Add(Note, FMargin(Metric::MarkGutter, 0.0f, 0.0f, Metric::Gap));
	}
	for (int32 Index = 0; Index < Choices.Num(); ++Index)
	{
		const TSharedRef<SCenizaRowButton> Row = SNew(SCenizaRowButton, Kit)
													 .Label(Choices[Index].Label)
													 .Dangerous(Choices[Index].bDangerous)
													 .Card(true)
													 .OnPressed(Choices[Index].OnChosen);
		AddItem(Row);
		Body->AddItem(Row, FMargin(0.0f, 0.0f, 0.0f, Metric::SmallGap));
		if (Index == InArgs._InitialChoice)
		{
			SetInitialItem(Row);
		}
	}
	SetColumnList(0, Body);

	const TArray<FCenizaBarAction> Actions = {
		{ECenizaPrompt::Confirm, InArgs._ConfirmHint, FSimpleDelegate::CreateSP(this, &SCenizaModal::ConfirmFocused)},
		{ECenizaPrompt::Back, InArgs._BackHint, InArgs._OnBack},
	};

	// A veil with no fades dims the whole screen.
	SetPageContent(
		SNew(SOverlay) + SOverlay::Slot()[SNew(SCenizaVeil).Opacity(Metric::ModalDimOpacity)] +
		SOverlay::Slot().Padding(Metric::SafeSide,
			Metric::SafeTop)[SNew(SVerticalBox) +
							 SVerticalBox::Slot()
								 .FillHeight(1.0f)
								 .HAlign(HAlign_Center)
								 .VAlign(
									 VAlign_Center)[SNew(SBox).WidthOverride(Metric::ModalWidth)[SNew(SCenizaPanel).Opacity(1.0f)[Body]]] +
							 SVerticalBox::Slot().AutoHeight().Padding(0.0f, Metric::SmallGap, 0.0f, 0.0f)[MakeActionBar(Actions)]]);
}

void SCenizaModal::Handle(Ceniza::EUiCommand Command)
{
	const bool bSide = Command == Ceniza::EUiCommand::Left || Command == Ceniza::EUiCommand::Right;
	if (bSide && Selector.IsValid())
	{
		Selector->HandleSide(Command == Ceniza::EUiCommand::Left ? -1 : 1);
		return;
	}
	SCenizaPage::Handle(Command);
}

void SCenizaModal::ConfirmFocused()
{
	Handle(Ceniza::EUiCommand::Confirm);
	ReleaseConfirm();
}
