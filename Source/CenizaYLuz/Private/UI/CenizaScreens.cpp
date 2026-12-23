#include "CenizaScreens.h"

#include "CenizaCharacterAssets.h"
#include "CenizaDataRows.h"
#include "CenizaTextSubsystem.h"
#include "CenizaUiStyle.h"
#include "Engine/DataTable.h"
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
	constexpr int32 GameTitleSize = 78;
	constexpr float CardWidth = 420.0f;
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

	/** The one-line list of controls (action and current keys), the same on the start and pause screens. */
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

	TSharedRef<SWidget> MakeNoticeBanner(const FText& Text)
	{
		return SNew(SBorder)
			.BorderImage(CenizaUi::Solid())
			.BorderBackgroundColor(CenizaUi::NoticeColor)
			.Padding(FMargin(20.0f, 12.0f))[MakeText(Text, CenizaUi::SmallSize, true)];
	}

	/** A small colour strip for a character's hair, outfit and accent (the name stays the real information). */
	TSharedRef<SWidget> MakeSwatch(const FString& Hex)
	{
		return SNew(SBox).WidthOverride(56.0f).HeightOverride(
			16.0f)[SNew(SBorder).BorderImage(CenizaUi::Solid()).BorderBackgroundColor(FLinearColor::FromSRGBColor(FColor::FromHex(Hex)))];
	}
} // namespace

namespace CenizaScreens
{
	TSharedRef<SCenizaScreen> MakeNotice(const FCenizaUiContext& Context, const FCenizaScreenActions& Actions)
	{
		TSharedRef<SCenizaButton> Continue = MakeButton(Context.T("Notice.Continue"), Actions.NoticeAccepted);
		TSharedRef<SCenizaScreen> Screen =
			SNew(SCenizaScreen)[SNew(SVerticalBox) +
								SVerticalBox::Slot().AutoHeight().Padding(
									0.0f, 0.0f, 0.0f, ScreensGap * 2)[MakeText(Context.T("Notice.Title"), CenizaUi::TitleSize, true)] +
								SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f,
									6.0f)[MakeText(Context.T("Notice.ContentTitle"), CenizaUi::HeadingSize, true, CenizaUi::AccentColor)] +
								SVerticalBox::Slot().AutoHeight().Padding(
									0.0f, 0.0f, 0.0f, ScreensGap * 1.5f)[MakeText(Context.T("Notice.Content"), CenizaUi::BodySize)] +
								SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f,
									6.0f)[MakeText(Context.T("Notice.LightTitle"), CenizaUi::HeadingSize, true, CenizaUi::AccentColor)] +
								SVerticalBox::Slot().AutoHeight().Padding(
									0.0f, 0.0f, 0.0f, ScreensGap * 1.5f)[MakeText(Context.T("Notice.Light"), CenizaUi::BodySize)] +
								SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, ScreensGap * 1.5f)[MakeText(
									Context.T("Notice.NoTimer"), CenizaUi::SmallSize, false, CenizaUi::TextDimColor)] +
								SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[SNew(SBox).WidthOverride(MenuButtonWidth)[Continue]]];
		Screen->SetDefaultFocus(Continue);
		return Screen;
	}

	TSharedRef<SCenizaScreen> MakeStart(const FCenizaUiContext& Context, const FCenizaScreenActions& Actions, const FCenizaStartView& View)
	{
		TSharedRef<SCenizaButton> Start =
			MakeButton(Context.T(View.bHasGame ? TEXT("Menu.NewGame") : TEXT("Menu.Start")), Actions.StartPressed);
		TSharedPtr<SCenizaButton> Continue;
		const TSharedRef<TWeakPtr<SCenizaScreen>> Owner = MakeShared<TWeakPtr<SCenizaScreen>>();
		TSharedRef<SVerticalBox> Banner = SNew(SVerticalBox);
		const auto AddBanner = [&Banner](const FText& Text)
		{ Banner->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, ScreensGap)[MakeNoticeBanner(Text)]; };
		if (View.bCorruptSettings)
		{
			AddBanner(Context.T("Settings.Corrupt"));
		}
		if (!View.SaveWarning.IsNone() && Context.Texts)
		{
			AddBanner(Context.Texts->Get(View.SaveWarning));
		}
		if (View.bDataCleared)
		{
			AddBanner(Context.T("Settings.Cleared"));
		}
		TSharedRef<SVerticalBox> Play = SNew(SVerticalBox);
		if (View.bHasGame)
		{
			Continue = MakeButton(Context.T("Menu.Continue"), Actions.ContinuePressed);
			Play->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, ScreensGap)[Continue.ToSharedRef()];
		}
		Play->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, ScreensGap)[Start];

		TSharedRef<SCenizaScreen> Screen =
			SNew(SCenizaScreen)
				.MaxWidth(1600.0f)
					[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Banner] +
						SVerticalBox::Slot().AutoHeight().Padding(
							0.0f, 0.0f, 0.0f, 8.0f)[MakeText(Context.T("Game.Title"), GameTitleSize, true)] +
						SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f,
							ScreensGap * 2)[MakeText(Context.T("Menu.Subtitle"), CenizaUi::HeadingSize, false, CenizaUi::TextDimColor)] +
						SVerticalBox::Slot().AutoHeight()
							[SNew(SHorizontalBox) +
								SHorizontalBox::Slot()
									.AutoWidth()
									.VAlign(VAlign_Top)
									.Padding(0.0f, 0.0f, 48.0f, 0.0f)[SNew(SBox).WidthOverride(MenuButtonWidth)
											[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Play] +
												SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f,
													6.0f)[MakeButton(Context.T("Menu.Arena"), Actions.ArenaPressed)] +
												SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, ScreensGap)[MakeText(
													Context.T("Menu.Arena.Hint"), CenizaUi::SmallSize, false, CenizaUi::TextDimColor)] +
												SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f,
													ScreensGap)[MakeButton(Context.T("Menu.Settings"), Actions.OpenSettings)] +
												SVerticalBox::Slot()
													.AutoHeight()[MakeLastButton(Context.T("Menu.Quit"), Actions.QuitRequested, Owner)]]] +
								SHorizontalBox::Slot().AutoWidth()[MakeControlsPanel(Context, Context.T("Menu.ControlsTitle"))]]];
		*Owner = Screen;
		Screen->SetDefaultFocus(Continue.IsValid() ? Continue : TSharedPtr<SCenizaButton>(Start));
		return Screen;
	}

	TSharedRef<SCenizaScreen> MakeSelect(const FCenizaUiContext& Context, const FCenizaScreenActions& Actions, FName CurrentCharacter)
	{
		TSharedRef<SHorizontalBox> Cards = SNew(SHorizontalBox);
		TSharedPtr<SWidget> First;
		TSharedPtr<SWidget> Current;

		const UDataTable* Table = LoadObject<UDataTable>(nullptr, CenizaCharacterAssets::CharactersTablePath);
		if (Table && Table->GetRowStruct() == FCenizaCharacterRow::StaticStruct())
		{
			for (const FName& RowName : Table->GetRowNames())
			{
				const FCenizaCharacterRow* Row = Table->FindRow<FCenizaCharacterRow>(RowName, TEXT("SelectScreen"), false);
				if (!Row)
				{
					continue;
				}
				const FText Name = Context.Texts ? Context.Texts->Get(Row->NameKey) : FText::FromName(Row->NameKey);
				const FText Tagline = Context.Texts ? Context.Texts->Get(Row->TaglineKey) : FText::FromName(Row->TaglineKey);
				const FText Play = FText::Format(FText::FromString(TEXT("{0} {1}")), Context.T("Select.Confirm"), Name);

				TSharedRef<SCenizaButton> Card =
					SNew(SCenizaButton)
						.OnPressed(FSimpleDelegate::CreateLambda([Actions, RowName]() { Actions.CharacterChosen(RowName); }))[SNew(SBox)
								.WidthOverride(CardWidth)[SNew(SVerticalBox) +
														  SVerticalBox::Slot().AutoHeight().Padding(
															  0.0f, 4.0f, 0.0f, 8.0f)[MakeText(Name, CenizaUi::TitleSize, true)] +
														  SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f,
															  12.0f)[MakeText(Tagline, CenizaUi::BodySize, false, CenizaUi::TextDimColor)] +
														  SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f,
															  12.0f)[SNew(SHorizontalBox) +
																	 SHorizontalBox::Slot().AutoWidth().Padding(
																		 0.0f, 0.0f, 8.0f, 0.0f)[MakeSwatch(Row->HairColor)] +
																	 SHorizontalBox::Slot().AutoWidth().Padding(
																		 0.0f, 0.0f, 8.0f, 0.0f)[MakeSwatch(Row->OutfitColor)] +
																	 SHorizontalBox::Slot().AutoWidth()[MakeSwatch(Row->AccentColor)]] +
														  SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f,
															  4.0f)[MakeText(Play, CenizaUi::BodySize, true, CenizaUi::AccentColor)]]];
				Cards->AddSlot().AutoWidth().Padding(0.0f, 0.0f, ScreensGap * 2, 0.0f)[Card];
				if (!First.IsValid())
				{
					First = Card;
				}
				if (RowName == CurrentCharacter)
				{
					Current = Card;
				}
			}
		}

		TSharedRef<SCenizaScreen> Screen =
			SNew(SCenizaScreen)
				.MaxWidth(1400.0f)
				.OnBack(FSimpleDelegate::CreateLambda(
					[Actions]()
					{
						Call(Actions.SelectBack);
					}))[SNew(SVerticalBox) +
						SVerticalBox::Slot().AutoHeight().Padding(
							0.0f, 0.0f, 0.0f, 8.0f)[MakeText(Context.T("Select.Title"), CenizaUi::TitleSize, true)] +
						SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f,
							ScreensGap * 2)[MakeText(Context.T("Select.Hint"), CenizaUi::HeadingSize, false, CenizaUi::TextDimColor)] +
						SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, ScreensGap * 2)[Cards] +
						SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[SNew(SBox).WidthOverride(
							MenuButtonWidth)[MakeButton(Context.T("Select.Back"), Actions.SelectBack)]]];
		Screen->SetDefaultFocus(Current.IsValid() ? Current : First);
		return Screen;
	}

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
