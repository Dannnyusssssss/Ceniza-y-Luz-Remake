#include "SCenizaSettingsPage.h"

#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#include "CenizaColorVision.h"
#include "CenizaDisplaySettings.h"
#include "CenizaSettingsChoices.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTextSubsystem.h"

#include "../Kit/SCenizaActionBar.h"
#include "../Kit/SCenizaArt.h"
#include "../Kit/SCenizaCapped.h"
#include "../Kit/SCenizaList.h"
#include "../Kit/SCenizaPanel.h"
#include "../Kit/SCenizaRowButton.h"
#include "../Kit/SCenizaThread.h"
#include "../Kit/SCenizaVeil.h"
#include "../Panels/CenizaPanelParts.h"
#include "SCenizaBindingRow.h"

using namespace CenizaUi;
using namespace Ceniza;

namespace
{
	constexpr int32 TabCount = static_cast<int32>(ECenizaSettingsTab::Count);
} // namespace

void SCenizaSettingsPage::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	SCenizaPage::Construct(SCenizaPage::FArguments().OnBack(InArgs._OnBack), InKit);
	OnLeave = InArgs._OnBack;
	OnClearData = InArgs._OnClearData;
	OnReadNotice = InArgs._OnReadNotice;
	OnAsk = InArgs._OnAsk;
	bShowCorrupt = InArgs._ShowCorrupt;
	bCanClearData = InArgs._CanClearData;
	Build(INDEX_NONE, 0.0f);
}

FText SCenizaSettingsPage::Said(const TCHAR* Key) const
{
	return Kit.Texts.IsValid() ? Kit.Texts->Get(FName(Key)) : FText::FromString(Key);
}

const FSettings& SCenizaSettingsPage::Current() const
{
	static const FSettings Defaults;
	return Kit.Settings.IsValid() ? Kit.Settings->GetSettings() : Defaults;
}

void SCenizaSettingsPage::Build(int32 FocusAt, float ScrollAt)
{
	EndCapture();
	ResetItems();
	BindingRows.Reset();
	List = SNew(SCenizaList);
	const TSharedRef<SWidget> Detail = MakeDetail();
	switch (Tab)
	{
		case ECenizaSettingsTab::Graphics:
			BuildGraphics();
			break;
		case ECenizaSettingsTab::Audio:
			BuildAudio();
			break;
		case ECenizaSettingsTab::Controls:
			BuildControls();
			break;
		default:
			BuildAccessibility();
			break;
	}
	BuildEnd();
	SetColumnList(0, List.ToSharedRef());

	const TSharedRef<SCenizaRowButton> Back = SNew(SCenizaRowButton, Kit).Label(Said(TEXT("Settings.Back"))).Card(true).OnPressed(OnLeave);
	AddItem(Back);

	const TArray<FCenizaBarAction> Actions = {
		{ECenizaPrompt::Confirm, Said(TEXT("ActionBar.Confirm")), FSimpleDelegate::CreateSP(this, &SCenizaSettingsPage::ConfirmFocused)},
		{ECenizaPrompt::Tabs, Said(TEXT("ActionBar.Tabs")), FSimpleDelegate::CreateSP(this, &SCenizaSettingsPage::StepTab, 1)},
		{ECenizaPrompt::Back, Said(TEXT("Select.Back")), OnLeave},
	};
	const TSharedRef<SWidget> Bar = MakeActionBar(Actions, CenizaPanelParts::BarWidth);
	const TSharedRef<SWidget> BarPanel = SNew(SCenizaPanel).Padding(FMargin(Metric::Gap, Metric::SmallGap))[Bar];
	// Its box goes with the bar, which hides while a question is on top.
	const TWeakPtr<SWidget> Weak = Bar;
	BarPanel->SetVisibility(TAttribute<EVisibility>::CreateLambda(
		[Weak]()
		{
			const TSharedPtr<SWidget> Pinned = Weak.Pin();
			const bool bGone = Pinned.IsValid() && Pinned->GetVisibility() == EVisibility::Hidden;
			return bGone ? EVisibility::Hidden : EVisibility::SelfHitTestInvisible;
		}));

	const TSharedRef<SWidget> Body =
		SNew(SHorizontalBox) +
		SHorizontalBox::Slot().FillWidth(CenizaPanelParts::ListWidth)[SNew(
			SCenizaPanel)[SNew(SVerticalBox) + SVerticalBox::Slot().FillHeight(1.0f)[List.ToSharedRef()] +
						  SVerticalBox::Slot().AutoHeight().Padding(0.0f, Metric::SmallGap, 0.0f, 0.0f)[Back]]] +
		SHorizontalBox::Slot().FillWidth(CenizaPanelParts::DetailWidth).VAlign(VAlign_Top).Padding(Metric::Gap, 0.0f, 0.0f, 0.0f)[Detail];

	constexpr float Width = CenizaPanelParts::ListWidth + Metric::Gap + CenizaPanelParts::DetailWidth;
	SetPageContent(SNew(SOverlay) + SOverlay::Slot()[SNew(SCenizaVeil).Opacity(CenizaPanelParts::SceneDim)] +
				   SOverlay::Slot().Padding(Metric::SafeSide, Metric::SafeTop)[SNew(SCenizaCapped)
						   .MaxWidth(Width)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[MakeHeader()] +
											SVerticalBox::Slot().FillHeight(1.0f).Padding(0.0f, Metric::Gap, 0.0f, Metric::SmallGap)[Body] +
											SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[BarPanel]]]);

	if (FocusAt == INDEX_NONE)
	{
		FocusAt = 0;
	}
	List->SetScrollOffset(ScrollAt);
	FocusIndex(FocusAt);
}

TSharedRef<SWidget> SCenizaSettingsPage::MakeHeader()
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	Box->AddSlot().AutoHeight()[CenizaKit::Text(Kit, ETextStyle::Title, Said(TEXT("Settings.Title")), Color::Cream())];
	Box->AddSlot().AutoHeight()[SNew(SCenizaTabStrip, Kit)
			.Tabs({Said(TEXT("Settings.Tab.Graphics")), Said(TEXT("Settings.Tab.Audio")), Said(TEXT("Settings.Tab.Controls")),
				Said(TEXT("Settings.Tab.Accessibility"))})
			.Index(static_cast<int32>(Tab))
			.Wrap(true)
			.OnChosen(
				SCenizaTabStrip::FOnTab::CreateSPLambda(this, [this](int32 Index) { SelectTab(static_cast<ECenizaSettingsTab>(Index)); }))];

	const auto Warning = [this, &Box](const TCHAR* Key, TFunction<bool()> IsShown)
	{
		const TSharedRef<SWidget> Line =
			SNew(SHorizontalBox) +
			SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[SNew(SCenizaArt).Art(CenizaUiArt::EArt::Warning).Side(TextPx(ETextStyle::Label, Kit.TextSize)).Tint(Color::Danger())] +
			SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.VAlign(VAlign_Center)
				.Padding(Metric::SmallGap, 0.0f, 0.0f, 0.0f)[CenizaKit::Text(Kit, ETextStyle::Label, Said(Key), Color::Danger())];
		Line->SetVisibility(TAttribute<EVisibility>::CreateLambda(
			[IsShown]() { return IsShown() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }));
		Box->AddSlot().AutoHeight().Padding(0.0f, Metric::SmallGap, 0.0f, 0.0f)[Line];
	};
	Warning(TEXT("Settings.Corrupt"), [this]() { return bShowCorrupt; });
	Warning(TEXT("Settings.SaveFailed"), [this]() { return bSaveFailed; });
	return SNew(SCenizaPanel).Padding(FMargin(Metric::PanelPadding, Metric::SmallGap))[Box];
}

TSharedRef<SWidget> SCenizaSettingsPage::MakeDetail()
{
	HelpTitle = CenizaKit::Text(Kit, ETextStyle::Button, FText::GetEmpty(), Color::Cream());
	HelpText = CenizaKit::Paragraph(Kit, ETextStyle::Body, FText::GetEmpty(), Color::Cream());
	return SNew(SCenizaPanel)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[HelpTitle.ToSharedRef()] +
							  SVerticalBox::Slot().AutoHeight().Padding(0.0f, Metric::SmallGap)[SNew(SCenizaThread)] +
							  SVerticalBox::Slot().AutoHeight()[HelpText.ToSharedRef()]];
}

void SCenizaSettingsPage::Change(TFunctionRef<void(FSettings&)> Edit)
{
	UCenizaSettingsSubsystem* Subsystem = Kit.Settings.Get();
	if (!Subsystem)
	{
		return;
	}
	const FSettings Before = Subsystem->GetSettings();
	FSettings Next = Before;
	Edit(Next);
	bSaveFailed = !Subsystem->SetSettings(Next);
	// The player has been in the settings: the damaged-file notice has done its job.
	bShowCorrupt = false;

	const FSettings& After = Subsystem->GetSettings();
	if (NeedsDisplayApply(Before, After))
	{
		CenizaDisplay::Apply(After);
	}
	if (Before.Colorblind != After.Colorblind)
	{
		CenizaColorVision::Apply(After.Colorblind);
	}
	Kit.bReduceMotion = After.bReduceMotion;
	if (Before.TextSize != After.TextSize && !bRebuildPending)
	{
		// On the next frame: the row is still handling the change.
		bRebuildPending = true;
		RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateSP(this, &SCenizaSettingsPage::Rebuild));
	}
}

EActiveTimerReturnType SCenizaSettingsPage::Rebuild(double CurrentTime, float DeltaTime)
{
	bRebuildPending = false;
	Refresh();
	return EActiveTimerReturnType::Stop;
}

void SCenizaSettingsPage::Refresh()
{
	Kit.TextSize = Current().TextSize;
	Kit.bReduceMotion = Current().bReduceMotion;
	Build(GetFocusedIndex(), List->GetScrollOffset());
}

void SCenizaSettingsPage::SelectTab(ECenizaSettingsTab NewTab)
{
	if (NewTab != Tab)
	{
		Tab = NewTab;
		Build(INDEX_NONE, 0.0f);
	}
}

void SCenizaSettingsPage::StepTab(int32 Step)
{
	SelectTab(static_cast<ECenizaSettingsTab>(StepIndex(static_cast<int32>(Tab), TabCount, Step, true)));
}

void SCenizaSettingsPage::Handle(EUiCommand Command)
{
	// While a key is awaited nothing moves: the key itself comes through HandleKey.
	if (IsCapturing())
	{
		return;
	}
	if (Command == EUiCommand::TabNext || Command == EUiCommand::TabPrevious)
	{
		StepTab(Command == EUiCommand::TabNext ? 1 : -1);
		return;
	}
	SCenizaPage::Handle(Command);
}

void SCenizaSettingsPage::ConfirmFocused()
{
	Handle(EUiCommand::Confirm);
	ReleaseConfirm();
}
