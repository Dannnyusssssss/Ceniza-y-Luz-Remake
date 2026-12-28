#include "SCenizaControlsPage.h"

#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#include "CenizaTextSubsystem.h"

#include "../Kit/SCenizaActionBar.h"
#include "../Kit/SCenizaList.h"
#include "../Kit/SCenizaPanel.h"
#include "../Kit/SCenizaRowButton.h"
#include "../Kit/SCenizaThread.h"
#include "../Kit/SCenizaVeil.h"

using namespace CenizaUi;

namespace
{
	/** What is done, and the key of the text with the keys that do it. */
	struct FControlRow
	{
		const TCHAR* Action;
		const TCHAR* Key;
	};
	constexpr FControlRow ControlRows[] = {
		{TEXT("Controls.Move.Action"), TEXT("Controls.Move.Key")},
		{TEXT("Controls.Walk.Action"), TEXT("Controls.Walk.Key")},
		{TEXT("Controls.Camera.Action"), TEXT("Controls.Camera.Key")},
		{TEXT("Controls.Attack.Action"), TEXT("Controls.Attack.Key")},
		{TEXT("Controls.Dodge.Action"), TEXT("Controls.Dodge.Key")},
		{TEXT("Controls.LockOn.Action"), TEXT("Controls.LockOn.Key")},
		{TEXT("Controls.Pulse.Action"), TEXT("Controls.Pulse.Key")},
		{TEXT("Controls.Dash.Action"), TEXT("Controls.Dash.Key")},
		{TEXT("Controls.Interact.Action"), TEXT("Controls.Interact.Key")},
		{TEXT("Controls.Inventory.Action"), TEXT("Controls.Inventory.Key")},
		{TEXT("Controls.Pause.Action"), TEXT("Controls.Pause.Key")},
		{TEXT("Controls.Mute.Action"), TEXT("Controls.Mute.Key")},
	};

	FText ControlsText(const FCenizaKit& Kit, const TCHAR* Key)
	{
		return Kit.Texts.IsValid() ? Kit.Texts->Get(FName(Key)) : FText::FromString(Key);
	}
} // namespace

void SCenizaControlsPage::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	SCenizaPage::Construct(SCenizaPage::FArguments().OnBack(InArgs._OnBack), InKit);

	List = SNew(SCenizaList);
	for (const FControlRow& Row : ControlRows)
	{
		const TSharedRef<STextBlock> Words = CenizaKit::Text(Kit, ETextStyle::Body, FText::GetEmpty(), Color::Light());
		Keys.Emplace(FName(Row.Key), Words);
		List->Add(SNew(SHorizontalBox) +
					  SHorizontalBox::Slot().FillWidth(0.55f).Padding(0.0f, 0.0f, Metric::Gap,
						  0.0f)[CenizaKit::Text(Kit, ETextStyle::Body, ControlsText(Kit, Row.Action), Color::Cream())] +
					  SHorizontalBox::Slot().FillWidth(0.45f)[Words],
			FMargin(Metric::MarkGutter, 0.0f, 0.0f, Metric::SmallGap));
	}
	ShowKeys();
	if (Kit.Device.IsValid())
	{
		Kit.Device->OnChanged.AddSP(this, &SCenizaControlsPage::ShowKeys);
	}
	SetColumnList(0, List.ToSharedRef());

	const TSharedRef<SCenizaRowButton> Back =
		SNew(SCenizaRowButton, Kit).Label(ControlsText(Kit, TEXT("Select.Back"))).Card(true).OnPressed(InArgs._OnBack);
	AddItem(Back);
	SetInitialItem(Back);

	const TArray<FCenizaBarAction> Actions = {
		{ECenizaPrompt::Confirm, ControlsText(Kit, TEXT("ActionBar.Confirm")),
			FSimpleDelegate::CreateSP(this, &SCenizaControlsPage::ConfirmFocused)},
		{ECenizaPrompt::Back, ControlsText(Kit, TEXT("Select.Back")), InArgs._OnBack},
	};

	const TSharedRef<SWidget> Panel =
		SNew(SCenizaPanel)[SNew(SVerticalBox) +
						   SVerticalBox::Slot().AutoHeight().Padding(Metric::MarkGutter, 0.0f, 0.0f,
							   0.0f)[CenizaKit::Text(Kit, ETextStyle::Title, ControlsText(Kit, TEXT("Pause.Controls")), Color::Cream())] +
						   SVerticalBox::Slot().AutoHeight().Padding(Metric::MarkGutter, Metric::SmallGap)[SNew(SCenizaThread)] +
						   SVerticalBox::Slot().FillHeight(1.0f)[List.ToSharedRef()] +
						   SVerticalBox::Slot().AutoHeight().Padding(0.0f, Metric::Gap, 0.0f, 0.0f)[Back]];

	SetPageContent(
		SNew(SOverlay) + SOverlay::Slot()[SNew(SCenizaVeil).Opacity(Metric::NoticeDimOpacity)] +
		SOverlay::Slot().Padding(Metric::SafeSide,
			Metric::SafeTop)[SNew(SVerticalBox) +
							 SVerticalBox::Slot()
								 .FillHeight(1.0f)
								 .HAlign(HAlign_Center)
								 .VAlign(VAlign_Center)[SNew(SBox).WidthOverride(Metric::NoticeWidth)[Panel]] +
							 SVerticalBox::Slot().AutoHeight().Padding(0.0f, Metric::SmallGap, 0.0f, 0.0f)[MakeActionBar(Actions)]]);
}

void SCenizaControlsPage::ShowKeys()
{
	const UCenizaTextSubsystem* Texts = Kit.Texts.Get();
	for (const TPair<FName, TSharedPtr<STextBlock>>& Entry : Keys)
	{
		Entry.Value->SetText(Texts ? Texts->GetWithKeys(Entry.Key) : FText::FromName(Entry.Key));
	}
}

void SCenizaControlsPage::Handle(Ceniza::EUiCommand Command)
{
	// There is one button: up and down move the list instead of the focus.
	if (Command == Ceniza::EUiCommand::Up || Command == Ceniza::EUiCommand::Down)
	{
		List->ScrollStep(Command == Ceniza::EUiCommand::Up ? -1 : 1);
		return;
	}
	SCenizaPage::Handle(Command);
}

void SCenizaControlsPage::ConfirmFocused()
{
	SCenizaPage::Handle(Ceniza::EUiCommand::Confirm);
	ReleaseConfirm();
}
