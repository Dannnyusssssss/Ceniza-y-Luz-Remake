#include "CenizaColorVision.h"
#include "CenizaDisplaySettings.h"
#include "CenizaSettingsChoices.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaUiStyle.h"
#include "Framework/Application/SlateApplication.h"
#include "SCenizaButton.h"
#include "SCenizaChoice.h"
#include "SCenizaScreen.h"
#include "SCenizaScrollBar.h"
#include "SCenizaSettingsScreen.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

using namespace Ceniza;

namespace
{
	constexpr float SettingsGap = 14.0f;
	/**
	 * Width of the screen's column, the same on every tab so that nothing moves when changing tab (a narrower window gives
	 * it what it has).
	 */
	constexpr float SettingsWidth = 1500.0f;
	/** What one notch of the wheel over the bar, or one push of the right stick, scrolls the list (design pixels). */
	constexpr float ScrollStep = 64.0f;
	/** Height reserved for the line of help under the list (two lines of small text). */
	constexpr float HelpHeight = 64.0f;

	struct FTabKey
	{
		const TCHAR* Text;
	};
	constexpr FTabKey TabKeys[] = {{TEXT("Settings.Tab.Graphics")}, {TEXT("Settings.Tab.Audio")}, {TEXT("Settings.Tab.Controls")},
		{TEXT("Settings.Tab.Accessibility")}};
} // namespace

void SCenizaSettingsScreen::Construct(
	const FArguments& InArgs, const FCenizaUiContext& InContext, const FCenizaScreenActions& InActions, bool bShowCorruptNotice)
{
	Context = InContext;
	Actions = InActions;
	bShowCorrupt = bShowCorruptNotice;
	Draft = Context.Settings ? Context.Settings->GetSettings() : FSettings();

	TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < static_cast<int32>(ETab::Count); ++Index)
	{
		const ETab Tab = static_cast<ETab>(Index);
		TabButtons[Index] = SNew(SCenizaButton)
								.Label(Context.T(TabKeys[Index].Text))
								.bSingleLine(true)
								.bSelected(Tab == CurrentTab)
								.OnPressed(FSimpleDelegate::CreateLambda([this, Tab]() { SelectTab(Tab); }))
								.OnFocused(FSimpleDelegate::CreateLambda(
									[this, Tab]()
									{
										if (Tab != CurrentTab)
										{
											SelectTab(Tab);
										}
									}));
		// Each tab starts at the width of its own name; the room left over is shared between them.
		Tabs->AddSlot().FillContentWidth(1.0f).Padding(
			0.0f, 0.0f, Index + 1 < static_cast<int32>(ETab::Count) ? SettingsGap : 0.0f, 0.0f)[TabButtons[Index].ToSharedRef()];
	}

	// The bar stands beside the list and shows while the list does not fit (large text, a small window).
	const TSharedRef<SCenizaScrollBar> Bar = SNew(SCenizaScrollBar)
												 .Style(&CenizaUi::ScrollBarStyle())
												 .Thickness(FVector2D(SCenizaScrollBar::Thickness, SCenizaScrollBar::Thickness));
	Rows = SNew(SScrollBox).ExternalScrollbar(Bar);
	Bar->OnWheel.BindLambda([this](float Delta) { ScrollRows(-Delta * ScrollStep); });

	const auto MakeBanner = [this](const TCHAR* Key, TFunction<bool()> IsShown) -> TSharedRef<SWidget>
	{
		return SNew(SBorder)
			.BorderImage(CenizaUi::Solid())
			.BorderBackgroundColor(CenizaUi::NoticeColor)
			.Padding(FMargin(20.0f, 10.0f))
			.Visibility_Lambda([IsShown]() { return IsShown() ? EVisibility::Visible : EVisibility::Collapsed; })[SNew(STextBlock)
					.Text(Context.T(Key))
					.Font(CenizaUi::Font(CenizaUi::SmallSize, true))
					.ColorAndOpacity(CenizaUi::TextColor)
					.AutoWrapText(true)];
	};

	TSharedRef<SHorizontalBox> Footer = SNew(SHorizontalBox);
	Footer->AddSlot().FillContentWidth(1.0f).Padding(
		0.0f, 0.0f, SettingsGap, 0.0f)[MakeFooterButton(Context.T("Settings.Apply"), [this]() { ApplyDraft(); })];
	Footer->AddSlot().FillContentWidth(1.0f).Padding(
		0.0f, 0.0f, SettingsGap, 0.0f)[MakeFooterButton(Context.T("Settings.Reset"), [this]() { ResetDraft(); })];
	if (Actions.ClearData)
	{
		Footer->AddSlot().FillContentWidth(1.0f).Padding(
			0.0f, 0.0f, SettingsGap, 0.0f)[MakeFooterButton(Context.T("Settings.ClearData"), Actions.ClearData)];
	}
	Footer->AddSlot().FillContentWidth(1.0f)[MakeFooterButton(Context.T("Settings.Back"), [this]() { Close(); })];

	SAssignNew(Frame, SCenizaScreen)
		.MaxWidth(SettingsWidth)
		.bFillHeight(true)
		.OnBack(FSimpleDelegate::CreateLambda([this]() { Close(); }))[SNew(SBox).WidthOverride(SettingsWidth)
				[SNew(SVerticalBox) +
					SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, SettingsGap)[SNew(STextBlock)
							.Text(Context.T("Settings.Title"))
							.Font(CenizaUi::Font(CenizaUi::TitleSize, true))
							.ColorAndOpacity(CenizaUi::TextColor)] +
					SVerticalBox::Slot().AutoHeight().Padding(
						0.0f, 0.0f, 0.0f, SettingsGap)[MakeBanner(TEXT("Settings.Corrupt"), [this]() { return bShowCorrupt; })] +
					SVerticalBox::Slot().AutoHeight().Padding(
						0.0f, 0.0f, 0.0f, SettingsGap)[MakeBanner(TEXT("Settings.SaveFailed"), [this]() { return bSaveFailed; })] +
					SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, SettingsGap)[Tabs] +
					SVerticalBox::Slot().FillHeight(1.0f).Padding(0.0f, 0.0f, 0.0f, SettingsGap)[SNew(SBorder)
							.BorderImage(CenizaUi::Solid())
							.BorderBackgroundColor(CenizaUi::PanelColor)
							.Padding(FMargin(12.0f))[SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1.0f)[Rows.ToSharedRef()] +
													 // Its place is kept: nothing moves when a tab has no need of it.
													 SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f, 0.0f,
														 0.0f)[SNew(SBox).WidthOverride(SCenizaScrollBar::Thickness + 4.0f)[Bar]]]] +
					SVerticalBox::Slot().AutoHeight().Padding(
						0.0f, 0.0f, 0.0f, SettingsGap)[SNew(SBox).HeightOverride(HelpHeight)[SNew(STextBlock)
							.Text_Lambda([this]() { return HelpText; })
							.Font(CenizaUi::Font(CenizaUi::SmallSize))
							.ColorAndOpacity(CenizaUi::TextDimColor)
							.AutoWrapText(true)]] +
					SVerticalBox::Slot().AutoHeight()[Footer]]];

	ChildSlot[Frame.ToSharedRef()];
	Frame->SetDefaultFocus(TabButtons[0]);
	SelectTab(ETab::Graphics);
}

TSharedRef<SWidget> SCenizaSettingsScreen::MakeFooterButton(const FText& Label, TFunction<void()> OnPressed)
{
	return SNew(SCenizaButton).Label(Label).bSingleLine(true).OnPressed(FSimpleDelegate::CreateLambda([OnPressed]() { OnPressed(); }));
}

TSharedPtr<SWidget> SCenizaSettingsScreen::GetDefaultFocus() const
{
	return Frame.IsValid() ? Frame->GetDefaultFocus() : nullptr;
}

void SCenizaSettingsScreen::SelectTab(ETab NewTab)
{
	if (bCapturing)
	{
		CancelCapture();
	}
	CurrentTab = NewTab;
	for (int32 Index = 0; Index < static_cast<int32>(ETab::Count); ++Index)
	{
		if (TabButtons[Index].IsValid())
		{
			TabButtons[Index]->SetSelected(static_cast<ETab>(Index) == NewTab);
		}
	}
	// Changing tab from a row (shoulder buttons, Page Up and Down) takes the row away: the focus goes to the new tab.
	const bool bFocusInRows = Rows->HasFocusedDescendants();
	Rows->ClearChildren();
	HelpText = FText::GetEmpty();
	switch (NewTab)
	{
		case ETab::Graphics:
			BuildGraphicsTab();
			break;
		case ETab::Audio:
			BuildAudioTab();
			break;
		case ETab::Controls:
			BuildControlsTab();
			break;
		default:
			BuildAccessibilityTab();
			break;
	}
	if (bFocusInRows)
	{
		FSlateApplication::Get().SetKeyboardFocus(TabButtons[static_cast<int32>(NewTab)], EFocusCause::SetDirectly);
	}
}

void SCenizaSettingsScreen::ScrollRows(float Amount)
{
	Rows->SetScrollOffset(FMath::Clamp(Rows->GetScrollOffset() + Amount, 0.0f, Rows->GetScrollOffsetOfEnd()));
}

void SCenizaSettingsScreen::ApplyDraft()
{
	if (!Context.Settings)
	{
		return;
	}
	const FSettings Before = Context.Settings->GetSettings();
	const bool bSaved = Context.Settings->SetSettings(Draft);
	const FSettings& After = Context.Settings->GetSettings();
	Draft = After;
	bSaveFailed = !bSaved;
	// The player has seen the settings screen: the damaged-file notice has done its job.
	bShowCorrupt = false;

	if (NeedsDisplayApply(Before, After))
	{
		CenizaDisplay::Apply(After);
	}
	if (Before.Colorblind != After.Colorblind)
	{
		CenizaColorVision::Apply(After.Colorblind);
	}
	if (Before.TextSize != After.TextSize && Actions.TextScaleChanged)
	{
		Actions.TextScaleChanged();
	}
}

void SCenizaSettingsScreen::ResetDraft()
{
	Draft = MakeRestoredSettings(Draft);
	SelectTab(CurrentTab);
}

void SCenizaSettingsScreen::Close()
{
	if (bCapturing)
	{
		CancelCapture();
		return;
	}
	if (Actions.SettingsClosed)
	{
		Actions.SettingsClosed();
	}
}

FReply SCenizaSettingsScreen::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent)
{
	// Shoulder buttons (or Page Up and Page Down) flip through the tabs.
	const FKey Key = KeyEvent.GetKey();
	// The right stick looks down or up the list; the focus stays where it is.
	if (Key == EKeys::Gamepad_RightStick_Down || Key == EKeys::Gamepad_RightStick_Up)
	{
		ScrollRows(Key == EKeys::Gamepad_RightStick_Down ? ScrollStep : -ScrollStep);
		return FReply::Handled();
	}
	int32 Direction = 0;
	if (Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::PageUp)
	{
		Direction = -1;
	}
	else if (Key == EKeys::Gamepad_RightShoulder || Key == EKeys::PageDown)
	{
		Direction = 1;
	}
	if (Direction != 0 && !KeyEvent.IsRepeat())
	{
		const int32 Next = StepIndex(static_cast<int32>(CurrentTab), static_cast<int32>(ETab::Count), Direction, true);
		SelectTab(static_cast<ETab>(Next));
		return FReply::Handled();
	}
	return FReply::Unhandled();
}
