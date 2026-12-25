#include "SCenizaButton.h"

#include "CenizaUiStyle.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/** Fill of a card with its own content when it has the focus: lighter than a resting one, the text stays light. */
	const FLinearColor CardFocusColor(0.300f, 0.250f, 0.370f, 1.0f);
	const FLinearColor DisabledColor(0.140f, 0.120f, 0.170f, 1.0f);
	const FLinearColor DisabledTextColor(0.700f, 0.670f, 0.630f, 1.0f);
	constexpr float ButtonFrameWidth = 4.0f;
	constexpr float BarHeight = 5.0f;
} // namespace

void SCenizaButton::Construct(const FArguments& InArgs)
{
	Label = InArgs._Label;
	OnPressed = InArgs._OnPressed;
	OnFocused = InArgs._OnFocused;
	bSelected = InArgs._bSelected;
	bEnabled = InArgs._bEnabled;
	bCustomContent = InArgs._Content.Widget != SNullWidget::NullWidget;

	TSharedRef<SWidget> Inner = SNullWidget::NullWidget;
	if (bCustomContent)
	{
		Inner = InArgs._Content.Widget;
	}
	else
	{
		const TSharedRef<STextBlock> Text = SNew(STextBlock)
												.Text_Lambda([this]() { return Label; })
												.Font(CenizaUi::Font(InArgs._FontSize, true))
												.ColorAndOpacity_Lambda([this]() { return GetTextColor(); })
												.AutoWrapText(!InArgs._bSingleLine)
												.WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);
		Inner = Text;
		if (InArgs._bSingleLine)
		{
			Inner = SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left)[Text];
		}
	}

	ChildSlot[SNew(SBorder)
			.BorderImage(CenizaUi::Solid())
			.BorderBackgroundColor_Lambda(
				[this]() { return HasKeyboardFocus() ? FSlateColor(CenizaUi::FrameColor) : FSlateColor(CenizaUi::Clear); })
			.Padding(ButtonFrameWidth)[SNew(SBorder)
					.BorderImage(CenizaUi::Solid())
					.BorderBackgroundColor_Lambda([this]() { return GetFillColor(); })
					.Padding(FMargin(16.0f, 10.0f, 16.0f, 6.0f))
						[SNew(SVerticalBox) +
							SVerticalBox::Slot().AutoHeight()
								[SNew(SHorizontalBox) +
									SHorizontalBox::Slot()
										.AutoWidth()
										.VAlign(VAlign_Center)
										.Padding(0.0f, 0.0f, 10.0f, 0.0f)[SNew(STextBlock)
												.Text(FText::FromString(TEXT(">")))
												.Font(CenizaUi::Font(InArgs._FontSize, true))
												.ColorAndOpacity_Lambda([this]() { return GetTextColor(); })
												.Visibility_Lambda([this]()
													{ return HasKeyboardFocus() ? EVisibility::HitTestInvisible : EVisibility::Hidden; })] +
									SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)[Inner]] +
							SVerticalBox::Slot().AutoHeight().Padding(
								0.0f, 6.0f, 0.0f, 0.0f)[SNew(SBox).HeightOverride(BarHeight)[SNew(SBorder)
									.BorderImage(CenizaUi::Solid())
									.BorderBackgroundColor_Lambda([this]()
										{ return bSelected ? FSlateColor(CenizaUi::TextColor) : FSlateColor(CenizaUi::Clear); })]]]]];
}

FSlateColor SCenizaButton::GetFillColor() const
{
	if (!bEnabled)
	{
		return DisabledColor;
	}
	if (HasKeyboardFocus())
	{
		return bCustomContent ? CardFocusColor : CenizaUi::AccentColor;
	}
	return CenizaUi::ButtonColor;
}

FSlateColor SCenizaButton::GetTextColor() const
{
	if (!bEnabled)
	{
		return DisabledTextColor;
	}
	return HasKeyboardFocus() && !bCustomContent ? CenizaUi::OnAccentColor : CenizaUi::TextColor;
}

void SCenizaButton::Press()
{
	if (bEnabled)
	{
		// The action may close the screen this button is on: keep the button and the delegate alive until it returns.
		const TSharedRef<SCenizaButton> KeepAlive = SharedThis(this);
		const FSimpleDelegate Action = OnPressed;
		Action.ExecuteIfBound();
	}
}

FReply SCenizaButton::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent)
{
	if (bEnabled && !KeyEvent.IsRepeat() && FSlateApplication::Get().GetNavigationActionFromKey(KeyEvent) == EUINavigationAction::Accept)
	{
		Press();
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SCenizaButton::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bEnabled && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		return FReply::Handled().CaptureMouse(AsShared());
	}
	return FReply::Unhandled();
}

FReply SCenizaButton::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton || !HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	const bool bInside = MyGeometry.IsUnderLocation(MouseEvent.GetScreenSpacePosition());
	if (bInside)
	{
		Press();
	}
	return FReply::Handled().ReleaseMouseCapture();
}

void SCenizaButton::OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	SCompoundWidget::OnMouseEnter(MyGeometry, MouseEvent);
	if (bEnabled)
	{
		// One focus only: the mouse and the keyboard point at the same button.
		FSlateApplication::Get().SetKeyboardFocus(AsShared(), EFocusCause::Mouse);
	}
}

FReply SCenizaButton::OnFocusReceived(const FGeometry& MyGeometry, const FFocusEvent& InFocusEvent)
{
	OnFocused.ExecuteIfBound();
	return FReply::Handled();
}
