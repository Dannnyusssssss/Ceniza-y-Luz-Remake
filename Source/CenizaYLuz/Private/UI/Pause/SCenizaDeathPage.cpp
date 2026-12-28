#include "SCenizaDeathPage.h"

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
	FText DeathText(const FCenizaKit& Kit, const TCHAR* Key)
	{
		return Kit.Texts.IsValid() ? Kit.Texts->Get(FName(Key)) : FText::FromString(Key);
	}
} // namespace

void SCenizaDeathPage::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	SCenizaPage::Construct(SCenizaPage::FArguments(), InKit);

	// Large text scrolls inside the panel instead of shrinking.
	const TSharedRef<SCenizaList> Body = SNew(SCenizaList);
	Body->Add(CenizaKit::Text(Kit, ETextStyle::Title, DeathText(Kit, TEXT("Death.Title")), Color::Cream()),
		FMargin(Metric::MarkGutter, 0.0f, 0.0f, 0.0f));
	Body->Add(SNew(SCenizaThread), FMargin(Metric::MarkGutter, Metric::SmallGap));
	Body->Add(CenizaKit::Paragraph(
				  Kit, ETextStyle::Body, DeathText(Kit, InArgs._Arena ? TEXT("Death.ArenaText") : TEXT("Death.Text")), Color::Cream()),
		FMargin(Metric::MarkGutter, 0.0f, 0.0f, Metric::Gap));
	const auto AddChoice = [this, &Body](const TCHAR* Key, const FSimpleDelegate& OnPressed)
	{
		const TSharedRef<SCenizaRowButton> Row = SNew(SCenizaRowButton, Kit).Label(DeathText(Kit, Key)).Card(true).OnPressed(OnPressed);
		AddItem(Row);
		Body->AddItem(Row, FMargin(0.0f, 0.0f, 0.0f, Metric::SmallGap));
		return Row;
	};
	SetInitialItem(AddChoice(TEXT("Death.Retry"), InArgs._OnRetry));
	AddChoice(TEXT("Death.ToStart"), InArgs._OnToStart);
	SetColumnList(0, Body);

	const TArray<FCenizaBarAction> Actions = {{ECenizaPrompt::Confirm, DeathText(Kit, TEXT("ActionBar.Confirm")),
		FSimpleDelegate::CreateSP(this, &SCenizaDeathPage::ConfirmFocused)}};

	const TSharedRef<SWidget> Card = SNew(SVerticalBox) +
									 SVerticalBox::Slot()
										 .FillHeight(1.0f)
										 .HAlign(HAlign_Center)
										 .VAlign(VAlign_Center)[SNew(SBox).WidthOverride(Metric::ModalWidth)[SNew(SCenizaPanel)[Body]]] +
									 SVerticalBox::Slot().AutoHeight().Padding(0.0f, Metric::SmallGap, 0.0f, 0.0f)[MakeActionBar(Actions)];
	Front = Card;

	SetPageContent(SNew(SOverlay) + SOverlay::Slot()[SNew(SCenizaVeil).Opacity(Metric::ModalDimOpacity)] +
				   SOverlay::Slot().Padding(Metric::SafeSide, Metric::SafeTop)[Card]);
}

void SCenizaDeathPage::SetCovered(bool bCovered)
{
	SCenizaPage::SetCovered(bCovered);
	if (Front.IsValid())
	{
		Front->SetVisibility(bCovered ? EVisibility::Hidden : EVisibility::SelfHitTestInvisible);
	}
}

FMotion SCenizaDeathPage::GetPageMotion() const
{
	FMotion Motion = Kit.Motion();
	Motion.Open = Kit.bReduceMotion ? 0.0f : DeathFadeSeconds;
	Motion.Slide = 0.0f;
	return Motion;
}

void SCenizaDeathPage::ConfirmFocused()
{
	Handle(Ceniza::EUiCommand::Confirm);
	ReleaseConfirm();
}
