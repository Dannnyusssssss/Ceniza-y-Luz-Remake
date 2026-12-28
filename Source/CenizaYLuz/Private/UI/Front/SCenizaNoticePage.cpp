#include "SCenizaNoticePage.h"

#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#include "CenizaSettingsSubsystem.h"
#include "CenizaTextSubsystem.h"

#include "../Kit/SCenizaActionBar.h"
#include "../Kit/SCenizaList.h"
#include "../Kit/SCenizaPanel.h"
#include "../Kit/SCenizaRowButton.h"
#include "../Kit/SCenizaSelector.h"
#include "../Kit/SCenizaThread.h"
#include "../Kit/SCenizaVeil.h"

using namespace CenizaUi;

namespace
{
	FText NoticeText(const FCenizaKit& Kit, const TCHAR* Key)
	{
		return Kit.Texts.IsValid() ? Kit.Texts->Get(FName(Key)) : FText::FromString(Key);
	}
} // namespace

void SCenizaNoticePage::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	SCenizaPage::Construct(SCenizaPage::FArguments().OnBack(InArgs._OnBack), InKit);
	OnAccepted = InArgs._OnAccepted;
	OnClose = InArgs._OnBack;
	Build();
}

TSharedRef<SCenizaSelector> SCenizaNoticePage::MakeSelector(ERow Row, const FText& Label, const TArray<FText>& Values, int32 Index)
{
	const TSharedRef<SCenizaSelector> Selector = SNew(SCenizaSelector, Kit)
													 .Label(Label)
													 .Values(Values)
													 .Index(Index)
													 .Card(true)
													 .ConfirmCycles(true)
													 .OnChanged_Lambda([this, Row](int32 Value) { Choose(Row, Value); });
	Selector->SetConfirmHint(NoticeText(Kit, TEXT("ActionBar.Change")));
	return Selector;
}

void SCenizaNoticePage::Build()
{
	ResetItems();
	const Ceniza::FSettings Settings = Kit.Settings.IsValid() ? Kit.Settings->GetSettings() : Ceniza::FSettings();
	const TArray<FText> NoYes = {NoticeText(Kit, TEXT("Settings.Off")), NoticeText(Kit, TEXT("Settings.On"))};
	const TArray<FText> Sizes = {NoticeText(Kit, TEXT("Settings.TextSize.Normal")), NoticeText(Kit, TEXT("Settings.TextSize.Large")),
		NoticeText(Kit, TEXT("Settings.TextSize.XLarge"))};

	// Everything but the title and the button scrolls; the words come first, so they are what is seen on opening.
	const TSharedRef<SCenizaList> Body = SNew(SCenizaList);
	const FMargin Words(Metric::MarkGutter, 0.0f, 0.0f, 0.0f);
	const auto Section = [this, &Body, &Words](const TCHAR* Title, const TCHAR* Text)
	{
		Body->Add(CenizaKit::Text(Kit, ETextStyle::Label, NoticeText(Kit, Title), Color::Light()), Words);
		Body->Add(CenizaKit::Paragraph(Kit, ETextStyle::Body, NoticeText(Kit, Text), Color::Cream()),
			FMargin(Metric::MarkGutter, 0.0f, 0.0f, Metric::Gap));
	};
	Section(TEXT("Notice.ContentTitle"), TEXT("Notice.Content"));
	Section(TEXT("Notice.LightTitle"), TEXT("Notice.Light"));

	const TSharedRef<SCenizaSelector> Flashing =
		MakeSelector(ERow::ReduceFlashing, NoticeText(Kit, TEXT("Settings.ReduceFlashing")), NoYes, Settings.bReduceFlashing ? 1 : 0);
	const TSharedRef<SCenizaSelector> Motion =
		MakeSelector(ERow::ReduceMotion, NoticeText(Kit, TEXT("Settings.ReduceMotion")), NoYes, Settings.bReduceMotion ? 1 : 0);
	SizeSelector = MakeSelector(ERow::TextSize, NoticeText(Kit, TEXT("Settings.TextSize")), Sizes, static_cast<int32>(Settings.TextSize));
	for (const TSharedRef<SCenizaSelector>& Selector : {Flashing, Motion, SizeSelector.ToSharedRef()})
	{
		AddItem(Selector);
		Body->AddItem(Selector, FMargin(0.0f, 0.0f, 0.0f, Metric::SmallGap));
	}
	Body->Add(CenizaKit::Text(Kit, ETextStyle::Label, NoticeText(Kit, TEXT("Notice.NoTimer")), Color::Mist()), Words);
	SetColumnList(0, Body);

	const TSharedRef<SCenizaRowButton> Continue =
		SNew(SCenizaRowButton, Kit).Label(NoticeText(Kit, TEXT("Notice.Continue"))).Card(true).OnPressed(OnAccepted);
	AddItem(Continue);
	SetInitialItem(Continue);

	TArray<FCenizaBarAction> Actions = {{ECenizaPrompt::Confirm, NoticeText(Kit, TEXT("ActionBar.Confirm")),
		FSimpleDelegate::CreateSP(this, &SCenizaNoticePage::ConfirmFocused)}};
	if (OnClose.IsBound())
	{
		Actions.Add({ECenizaPrompt::Back, NoticeText(Kit, TEXT("Select.Back")), OnClose});
	}

	const TSharedRef<SWidget> Panel =
		SNew(SCenizaPanel)[SNew(SVerticalBox) +
						   SVerticalBox::Slot().AutoHeight().Padding(
							   Words)[CenizaKit::Text(Kit, ETextStyle::Title, NoticeText(Kit, TEXT("Notice.Title")), Color::Cream())] +
						   SVerticalBox::Slot().AutoHeight().Padding(Metric::MarkGutter, Metric::SmallGap)[SNew(SCenizaThread)] +
						   SVerticalBox::Slot().FillHeight(1.0f)[Body] +
						   SVerticalBox::Slot().AutoHeight().Padding(0.0f, Metric::Gap, 0.0f, 0.0f)[Continue]];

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

void SCenizaNoticePage::Choose(ERow Row, int32 Value)
{
	UCenizaSettingsSubsystem* Subsystem = Kit.Settings.Get();
	if (!Subsystem)
	{
		return;
	}
	Ceniza::FSettings Settings = Subsystem->GetSettings();
	switch (Row)
	{
		case ERow::ReduceFlashing:
			Settings.bReduceFlashing = Value != 0;
			break;
		case ERow::ReduceMotion:
			Settings.bReduceMotion = Value != 0;
			Kit.bReduceMotion = Value != 0;
			break;
		case ERow::TextSize:
			Settings.TextSize = static_cast<Ceniza::ETextSize>(Value);
			break;
	}
	Subsystem->SetSettings(Settings);
	if (Row == ERow::TextSize && !bRebuildPending)
	{
		// On the next frame: the selector is still handling the change.
		Kit.TextSize = Subsystem->GetSettings().TextSize;
		bRebuildPending = true;
		RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateSP(this, &SCenizaNoticePage::Rebuild));
	}
}

EActiveTimerReturnType SCenizaNoticePage::Rebuild(double CurrentTime, float DeltaTime)
{
	bRebuildPending = false;
	Build();
	SetInitialItem(SizeSelector.ToSharedRef());
	FocusInitial();
	return EActiveTimerReturnType::Stop;
}

void SCenizaNoticePage::ConfirmFocused()
{
	Handle(Ceniza::EUiCommand::Confirm);
	ReleaseConfirm();
}
