#include "CenizaAdventureScreens.h"

#include "CenizaScreens.h"
#include "CenizaUiStyle.h"
#include "SCenizaButton.h"
#include "SCenizaScreen.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float PanelGap = 12.0f;
	constexpr float DialogueWidth = 1100.0f;
	constexpr float ListWidth = 900.0f;
	constexpr float ActionWidth = 320.0f;

	TSharedRef<SWidget> PanelText(const FText& Text, int32 Size, bool bBold = false, const FLinearColor& Color = CenizaUi::TextColor)
	{
		return SNew(STextBlock).Text(Text).Font(CenizaUi::Font(Size, bBold)).ColorAndOpacity(Color).AutoWrapText(true);
	}

	TSharedRef<SWidget> Framed(const TSharedRef<SWidget>& Content)
	{
		return SNew(SBorder)
			.BorderImage(CenizaUi::Solid())
			.BorderBackgroundColor(CenizaUi::PanelColor)
			.Padding(FMargin(32.0f, 24.0f))[Content];
	}

	TSharedRef<SCenizaButton> PanelButton(const FText& Label, const TFunction<void()>& OnPressed)
	{
		return SNew(SCenizaButton).Label(Label).OnPressed(FSimpleDelegate::CreateLambda([OnPressed]() { OnPressed(); }));
	}

	FOnKeyDown Keys(const TFunction<bool(const FKey&)>& OnKey)
	{
		return FOnKeyDown::CreateLambda([OnKey](const FGeometry&, const FKeyEvent& Event)
			{ return OnKey && OnKey(Event.GetKey()) ? FReply::Handled() : FReply::Unhandled(); });
	}
} // namespace

namespace CenizaAdventureScreens
{
	TSharedRef<SCenizaScreen> MakeDialogue(const FCenizaUiContext& Context, const FText& Speaker, const FText& Line, const FText& Button,
		const FText& Hint, TFunction<void()> OnNext, TFunction<void()> OnClose, TFunction<bool(const FKey&)> OnKey)
	{
		const TSharedRef<SCenizaButton> Next = PanelButton(Button, OnNext);
		TSharedRef<SCenizaScreen> Screen =
			SNew(SCenizaScreen)
				.MaxWidth(DialogueWidth)
				.bAnchorBottom(true)
				.OnKey(Keys(OnKey))
				.OnBack(FSimpleDelegate::CreateLambda([OnClose]() { OnClose(); }))[SNew(SBox).WidthOverride(DialogueWidth)[Framed(
					SNew(SVerticalBox) +
					SVerticalBox::Slot().AutoHeight().Padding(
						0.0f, 0.0f, 0.0f, PanelGap)[PanelText(Speaker, CenizaUi::HeadingSize, true, CenizaUi::AccentColor)] +
					SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, PanelGap * 2)[PanelText(Line, CenizaUi::BodySize)] +
					SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox) +
													  SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)[PanelText(
														  Hint, CenizaUi::SmallSize, false, CenizaUi::TextDimColor)] +
													  SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(ActionWidth)[Next]]])]];
		Screen->SetDefaultFocus(Next);
		return Screen;
	}

	TSharedRef<SCenizaScreen> MakeSign(
		const FCenizaUiContext& Context, const FText& Text, TFunction<void()> OnClose, TFunction<bool(const FKey&)> OnKey)
	{
		const TSharedRef<SCenizaButton> Close = PanelButton(Context.T("Dialogue.Close"), OnClose);
		TSharedRef<SCenizaScreen> Screen =
			SNew(SCenizaScreen)
				.MaxWidth(DialogueWidth)
				.bAnchorBottom(true)
				.OnKey(Keys(OnKey))
				.OnBack(FSimpleDelegate::CreateLambda([OnClose]() { OnClose(); }))[SNew(SBox).WidthOverride(DialogueWidth)[Framed(
					SNew(SVerticalBox) +
					SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, PanelGap * 2)[PanelText(Text, CenizaUi::BodySize)] +
					SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[SNew(SBox).WidthOverride(ActionWidth)[Close]])]];
		Screen->SetDefaultFocus(Close);
		return Screen;
	}

	TSharedRef<SCenizaScreen> MakeShop(const FCenizaUiContext& Context, const FCenizaShopView& View, TFunction<void(int32)> OnBuy,
		TFunction<void()> OnSell, TFunction<void()> OnClose)
	{
		TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
		List->AddSlot().AutoHeight()[PanelText(Context.T("Shop.Title"), CenizaUi::HeadingSize, true)];
		List->AddSlot().AutoHeight().Padding(
			0.0f, 0.0f, 0.0f, PanelGap)[PanelText(View.Sparks, CenizaUi::BodySize, true, CenizaUi::AccentColor)];

		TArray<TSharedRef<SCenizaButton>> Buttons;
		for (int32 Index = 0; Index < View.Lines.Num(); ++Index)
		{
			const FCenizaShopLine& Line = View.Lines[Index];
			const FText Right = Line.Reason.IsEmpty() ? Context.T("Shop.Buy") : Line.Reason;
			// Unavailable offers stay selectable: pressing one says why, and the reason is written on it.
			const TSharedRef<SCenizaButton> Button =
				SNew(SCenizaButton)
					.OnPressed(FSimpleDelegate::CreateLambda([OnBuy, Index]()
						{ OnBuy(Index); }))[SNew(SHorizontalBox) +
											SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, PanelGap,
												0.0f)[SNew(SVerticalBox) +
													  SVerticalBox::Slot().AutoHeight()[PanelText(Line.Name, CenizaUi::BodySize, true)] +
													  SVerticalBox::Slot().AutoHeight()[PanelText(
														  Line.Description, CenizaUi::SmallSize, false, CenizaUi::TextDimColor)]] +
											SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(
												ActionWidth * 0.7f)[SNew(SVerticalBox) +
																	SVerticalBox::Slot().AutoHeight().HAlign(
																		HAlign_Right)[PanelText(Line.Price, CenizaUi::SmallSize, true)] +
																	SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[PanelText(
																		Right, CenizaUi::SmallSize, false, CenizaUi::AccentColor)]]]];
			Buttons.Add(Button);
			List->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, PanelGap)[Button];
		}
		const TSharedRef<SCenizaButton> Sell = PanelButton(View.Sell, OnSell);
		const TSharedRef<SCenizaButton> Close = PanelButton(Context.T("Shop.Close"), OnClose);
		Buttons.Add(Sell);
		Buttons.Add(Close);
		List->AddSlot().AutoHeight().Padding(0.0f, PanelGap, 0.0f, PanelGap)[Sell];
		List->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, PanelGap)[Close];
		List->AddSlot().AutoHeight()[PanelText(View.Feedback, CenizaUi::BodySize, true, CenizaUi::AccentColor)];

		TSharedRef<SCenizaScreen> Screen =
			SNew(SCenizaScreen)
				.MaxWidth(ListWidth)
				.bTransparent(true)
				.OnBack(FSimpleDelegate::CreateLambda([OnClose]() { OnClose(); }))[SNew(SBox).WidthOverride(ListWidth)[Framed(List)]];
		Screen->SetDefaultFocus(Buttons[FMath::Clamp(View.Focus, 0, Buttons.Num() - 1)]);
		return Screen;
	}

	TSharedRef<SCenizaScreen> MakeInventory(const FCenizaUiContext& Context, const FCenizaInventoryView& View, TFunction<void()> OnDrink,
		TFunction<void()> OnClose, TFunction<bool(const FKey&)> OnKey)
	{
		TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
		List->AddSlot().AutoHeight().Padding(
			0.0f, 0.0f, 0.0f, PanelGap)[PanelText(Context.T("Inventory.Title"), CenizaUi::HeadingSize, true)];
		for (const FText& Line : View.Lines)
		{
			List->AddSlot().AutoHeight().Padding(0.0f, 2.0f)[PanelText(Line, CenizaUi::SmallSize)];
		}
		const TSharedRef<SCenizaButton> Drink = PanelButton(Context.T("Inventory.Drink"), OnDrink);
		const TSharedRef<SCenizaButton> Close = PanelButton(Context.T("Inventory.Close"), OnClose);
		List->AddSlot().AutoHeight().Padding(0.0f, PanelGap, 0.0f, PanelGap)[Drink];
		List->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, PanelGap)[Close];
		List->AddSlot().AutoHeight()[PanelText(View.Feedback, CenizaUi::BodySize, true, CenizaUi::AccentColor)];

		TSharedRef<SCenizaScreen> Screen =
			SNew(SCenizaScreen)
				.MaxWidth(ListWidth)
				.bTransparent(true)
				.OnKey(Keys(OnKey))
				.OnBack(FSimpleDelegate::CreateLambda([OnClose]() { OnClose(); }))[SNew(SBox).WidthOverride(ListWidth)[Framed(List)]];
		Screen->SetDefaultFocus(Drink);
		return Screen;
	}
} // namespace CenizaAdventureScreens
