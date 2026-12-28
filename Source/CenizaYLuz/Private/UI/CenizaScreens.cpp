#include "CenizaScreens.h"

#include "CenizaTextSubsystem.h"
#include "CenizaUiStyle.h"
#include "SCenizaButton.h"
#include "SCenizaScreen.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

FText FCenizaUiContext::T(const TCHAR* Key) const
{
	return Texts ? Texts->Get(FName(Key)) : FText::FromString(Key);
}

FText FCenizaUiContext::Keys(const TCHAR* Key) const
{
	return Texts ? Texts->GetWithKeys(FName(Key)) : FText::FromString(Key);
}

namespace
{
	/** Space between blocks of a screen, in design pixels. */
	constexpr float ScreensGap = 18.0f;
	constexpr float ControlsWidth = 640.0f;
	constexpr float MenuButtonWidth = 480.0f;

	TSharedRef<SWidget> MakeText(const FText& Text, int32 Size, bool bBold = false, const FLinearColor& Color = CenizaUi::TextColor,
		ETextJustify::Type Justify = ETextJustify::Left)
	{
		return SNew(STextBlock)
			.Text(Text)
			.Font(CenizaUi::Font(Size, bBold))
			.ColorAndOpacity(Color)
			.Justification(Justify)
			.AutoWrapText(true);
	}

	TSharedRef<SCenizaButton> MakeButton(const FText& Label, TFunction<void()> OnPressed)
	{
		return SNew(SCenizaButton).Label(Label).OnPressed(FSimpleDelegate::CreateLambda([OnPressed]() { OnPressed(); }));
	}

	/** The last button of a screen whose other column can be longer: reaching it scrolls to the foot. */
	TSharedRef<SCenizaButton> MakeLastButton(
		const FText& Label, TFunction<void()> OnPressed, const TSharedRef<TWeakPtr<SCenizaScreen>>& Owner)
	{
		return SNew(SCenizaButton)
			.Label(Label)
			.OnPressed(FSimpleDelegate::CreateLambda([OnPressed]() { OnPressed(); }))
			.OnFocused(FSimpleDelegate::CreateLambda(
				[Owner]()
				{
					if (const TSharedPtr<SCenizaScreen> Screen = Owner->Pin())
					{
						Screen->ScrollToFoot();
					}
				}));
	}

	void Call(const TFunction<void()>& Action)
	{
		if (Action)
		{
			Action();
		}
	}

	/** The one-line list of controls (action and current keys), on the pause screen. */
	TSharedRef<SWidget> MakeControlsPanel(const FCenizaUiContext& Context, const FText& Title)
	{
		struct FRow
		{
			const TCHAR* Action;
			const TCHAR* Key;
		};
		static constexpr FRow Rows[] = {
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

		TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
		for (const FRow& Row : Rows)
		{
			List->AddSlot().AutoHeight().Padding(
				0.0f, 4.0f)[SNew(SHorizontalBox) +
							SHorizontalBox::Slot().FillWidth(0.6f).Padding(
								0.0f, 0.0f, 12.0f, 0.0f)[MakeText(Context.T(Row.Action), CenizaUi::SmallSize)] +
							SHorizontalBox::Slot().FillWidth(
								0.4f)[MakeText(Context.Keys(Row.Key), CenizaUi::SmallSize, true, CenizaUi::AccentColor)]];
		}

		return SNew(SBox).WidthOverride(ControlsWidth)[SNew(SBorder)
				.BorderImage(CenizaUi::Solid())
				.BorderBackgroundColor(CenizaUi::PanelColor)
				.Padding(FMargin(24.0f,
					18.0f))[SNew(SVerticalBox) +
							SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)[MakeText(Title, CenizaUi::BodySize, true)] +
							SVerticalBox::Slot().AutoHeight()[List]]];
	}
} // namespace

namespace CenizaScreens
{
	TSharedRef<SCenizaScreen> MakePause(const FCenizaUiContext& Context, const FCenizaScreenActions& Actions, bool bByFocusLoss)
	{
		TSharedRef<SCenizaButton> Resume = MakeButton(Context.T("Pause.Resume"), Actions.Resume);
		const TSharedRef<TWeakPtr<SCenizaScreen>> Owner = MakeShared<TWeakPtr<SCenizaScreen>>();
		TSharedRef<SCenizaScreen> Screen =
			SNew(SCenizaScreen)
				.MaxWidth(1600.0f)
				.OnBack(FSimpleDelegate::CreateLambda(
					[Actions]()
					{
						Call(Actions.Resume);
					}))[SNew(SVerticalBox) +
						SVerticalBox::Slot().AutoHeight().Padding(
							0.0f, 0.0f, 0.0f, 8.0f)[MakeText(Context.T("Pause.Title"), CenizaUi::TitleSize, true)] +
						SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f,
							ScreensGap * 2)[MakeText(Context.T(bByFocusLoss ? TEXT("Pause.FocusLost") : TEXT("Pause.Paused")),
							CenizaUi::HeadingSize, false, CenizaUi::TextDimColor)] +
						SVerticalBox::Slot().AutoHeight()
							[SNew(SHorizontalBox) +
								SHorizontalBox::Slot()
									.AutoWidth()
									.VAlign(VAlign_Top)
									.Padding(0.0f, 0.0f, 48.0f, 0.0f)[SNew(SBox).WidthOverride(
										MenuButtonWidth)[SNew(SVerticalBox) +
														 SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, ScreensGap)[Resume] +
														 SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f,
															 ScreensGap)[MakeButton(Context.T("Pause.Settings"), Actions.OpenSettings)] +
														 SVerticalBox::Slot().AutoHeight()[MakeLastButton(
															 Context.T("Pause.ToStart"), Actions.ToStartRequested, Owner)]]] +
								SHorizontalBox::Slot().AutoWidth()[MakeControlsPanel(Context, Context.T("Pause.Controls"))]]];
		*Owner = Screen;
		Screen->SetDefaultFocus(Resume);
		return Screen;
	}

	TSharedRef<SCenizaScreen> MakeDeath(const FCenizaUiContext& Context, const FCenizaScreenActions& Actions, bool bArena)
	{
		TSharedRef<SCenizaButton> Retry = MakeButton(Context.T("Death.Retry"), Actions.RetryPressed);
		TSharedRef<SCenizaScreen> Screen =
			SNew(SCenizaScreen)
				.MaxWidth(1200.0f)
					[SNew(SVerticalBox) +
						SVerticalBox::Slot().AutoHeight().Padding(
							0.0f, 0.0f, 0.0f, 8.0f)[MakeText(Context.T("Death.Title"), CenizaUi::TitleSize, true)] +
						SVerticalBox::Slot().AutoHeight().Padding(
							0.0f, 0.0f, 0.0f, ScreensGap * 2)[MakeText(Context.T(bArena ? TEXT("Death.ArenaText") : TEXT("Death.Text")),
							CenizaUi::HeadingSize, false, CenizaUi::TextDimColor)] +
						SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[SNew(SBox).WidthOverride(MenuButtonWidth)
								[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, ScreensGap)[Retry] +
									SVerticalBox::Slot().AutoHeight()[MakeButton(Context.T("Death.ToStart"), Actions.ToStartRequested)]]]];
		Screen->SetDefaultFocus(Retry);
		return Screen;
	}

	TSharedRef<SCenizaScreen> MakeConfirm(
		const FText& Message, const FText& Yes, const FText& No, TFunction<void()> OnYes, TFunction<void()> OnNo)
	{
		TSharedRef<SCenizaButton> NoButton = MakeButton(No, OnNo);
		TSharedRef<SCenizaScreen> Screen =
			SNew(SCenizaScreen)
				.MaxWidth(1100.0f)
				.bTransparent(true)
				.OnBack(FSimpleDelegate::CreateLambda([OnNo]() { Call(OnNo); }))[SNew(SBorder)
						.BorderImage(CenizaUi::Solid())
						.BorderBackgroundColor(CenizaUi::PanelColor)
						.Padding(FMargin(40.0f,
							32.0f))[SNew(SVerticalBox) +
									SVerticalBox::Slot().AutoHeight().Padding(
										0.0f, 0.0f, 0.0f, ScreensGap * 2)[MakeText(Message, CenizaUi::HeadingSize, true)] +
									SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox) +
																	  SHorizontalBox::Slot().FillWidth(1.0f).Padding(
																		  0.0f, 0.0f, ScreensGap, 0.0f)[NoButton] +
																	  SHorizontalBox::Slot().FillWidth(1.0f)[MakeButton(Yes, OnYes)]]]];
		Screen->SetDefaultFocus(NoButton);
		return Screen;
	}
} // namespace CenizaScreens
