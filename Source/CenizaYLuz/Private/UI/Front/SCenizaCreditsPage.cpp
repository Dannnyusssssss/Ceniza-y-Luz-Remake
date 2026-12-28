#include "SCenizaCreditsPage.h"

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
	FText CreditsText(const FCenizaKit& Kit, const TCHAR* Key)
	{
		return Kit.Texts.IsValid() ? Kit.Texts->Get(FName(Key)) : FText::FromString(Key);
	}
} // namespace

void SCenizaCreditsPage::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	SCenizaPage::Construct(SCenizaPage::FArguments().OnBack(InArgs._OnBack), InKit);

	const TSharedRef<SCenizaList> Body = SNew(SCenizaList);
	const auto Line = [this, &Body](const TCHAR* Key, ETextStyle Style, const FLinearColor& Color)
	{ Body->Add(CenizaKit::Paragraph(Kit, Style, CreditsText(Kit, Key), Color), FMargin(Metric::MarkGutter, 0.0f, 0.0f, Metric::Gap)); };
	Line(TEXT("Credits.Made"), ETextStyle::Body, Color::Cream());
	Line(TEXT("Credits.Art"), ETextStyle::Body, Color::Cream());
	Line(TEXT("Credits.Thanks"), ETextStyle::Body, Color::Light());
	Line(TEXT("Credits.Engine"), ETextStyle::Body, Color::Mist());
	Line(TEXT("Credits.Licenses"), ETextStyle::Body, Color::Mist());
	SetColumnList(0, Body);

	const TSharedRef<SCenizaRowButton> Back =
		SNew(SCenizaRowButton, Kit).Label(CreditsText(Kit, TEXT("Select.Back"))).Card(true).OnPressed(InArgs._OnBack);
	AddItem(Back);
	SetInitialItem(Back);

	const TArray<FCenizaBarAction> Actions = {
		{ECenizaPrompt::Confirm, CreditsText(Kit, TEXT("ActionBar.Confirm")),
			FSimpleDelegate::CreateSP(this, &SCenizaCreditsPage::ConfirmFocused)},
		{ECenizaPrompt::Back, CreditsText(Kit, TEXT("Select.Back")), InArgs._OnBack},
	};

	const TSharedRef<SWidget> Panel =
		SNew(SCenizaPanel)[SNew(SVerticalBox) +
						   SVerticalBox::Slot().AutoHeight().Padding(Metric::MarkGutter, 0.0f, 0.0f,
							   0.0f)[CenizaKit::Text(Kit, ETextStyle::Title, CreditsText(Kit, TEXT("Menu.Credits")), Color::Cream())] +
						   SVerticalBox::Slot().AutoHeight().Padding(Metric::MarkGutter, Metric::SmallGap)[SNew(SCenizaThread)] +
						   SVerticalBox::Slot().FillHeight(1.0f)[Body] +
						   SVerticalBox::Slot().AutoHeight().Padding(0.0f, Metric::Gap, 0.0f, 0.0f)[Back]];

	SetPageContent(
		SNew(SOverlay) + SOverlay::Slot()[SNew(SCenizaVeil).Opacity(Metric::NoticeDimOpacity)] +
		SOverlay::Slot().Padding(Metric::SafeSide,
			Metric::SafeTop)[SNew(SVerticalBox) +
							 SVerticalBox::Slot()
								 .FillHeight(1.0f)
								 .HAlign(HAlign_Center)
								 .VAlign(VAlign_Center)[SNew(SBox).WidthOverride(Metric::CreditsWidth)[Panel]] +
							 SVerticalBox::Slot().AutoHeight().Padding(0.0f, Metric::SmallGap, 0.0f, 0.0f)[MakeActionBar(Actions)]]);
}

void SCenizaCreditsPage::Handle(Ceniza::EUiCommand Command)
{
	// There is one button: up and down move the words instead of the focus.
	if (Command == Ceniza::EUiCommand::Up)
	{
		Command = Ceniza::EUiCommand::PageUp;
	}
	else if (Command == Ceniza::EUiCommand::Down)
	{
		Command = Ceniza::EUiCommand::PageDown;
	}
	SCenizaPage::Handle(Command);
}

void SCenizaCreditsPage::ConfirmFocused()
{
	SCenizaPage::Handle(Ceniza::EUiCommand::Confirm);
	ReleaseConfirm();
}
