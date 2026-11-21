#include "SCenizaChoice.h"

#include "CenizaSettingsChoices.h"
#include "CenizaUiStyle.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float ChoiceFrameWidth = 4.0f;
	constexpr float ValueWidth = 330.0f;
	constexpr float ArrowWidth = 44.0f;
} // namespace

void SCenizaChoice::Construct(const FArguments& InArgs)
{
	Label = InArgs._Label;
	Options = InArgs._Options;
	bWrap = InArgs._bWrap;
	OnChanged = InArgs._OnChanged;
	OnFocused = InArgs._OnFocused;
	Selected = Options.Num() > 0 ? FMath::Clamp(InArgs._Selected, 0, Options.Num() - 1) : 0;
	const int32 FontSize = InArgs._FontSize;

	const auto MakeArrow = [this, FontSize](const TCHAR* Glyph, int32 Delta) -> TSharedRef<SWidget>
	{
		return SNew(SBox).WidthOverride(ArrowWidth)[SNew(SBorder)
				.BorderImage(CenizaUi::Solid())
				.BorderBackgroundColor(CenizaUi::PanelColor)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				.OnMouseButtonDown_Lambda(
					[this, Delta](const FGeometry&, const FPointerEvent& Event)
					{
						if (Event.GetEffectingButton() == EKeys::LeftMouseButton)
						{
							Move(Delta);
							return FReply::Handled();
						}
						return FReply::Unhandled();
					})[SNew(STextBlock)
						.Text(FText::FromString(Glyph))
						.Font(CenizaUi::Font(FontSize, true))
						.ColorAndOpacity(CenizaUi::TextColor)]];
	};

	ChildSlot[SNew(SBorder)
			.BorderImage(CenizaUi::Solid())
			.BorderBackgroundColor_Lambda(
				[this]() { return HasKeyboardFocus() ? FSlateColor(CenizaUi::FrameColor) : FSlateColor(CenizaUi::Clear); })
			.Padding(ChoiceFrameWidth)[SNew(SBorder)
					.BorderImage(CenizaUi::Solid())
					.BorderBackgroundColor_Lambda([this]() { return GetFillColor(); })
					.Padding(FMargin(16.0f,
						8.0f))[SNew(SHorizontalBox) +
							   SHorizontalBox::Slot()
								   .AutoWidth()
								   .VAlign(VAlign_Center)
								   .Padding(0.0f, 0.0f, 10.0f, 0.0f)[SNew(STextBlock)
										   .Text(FText::FromString(TEXT(">")))
										   .Font(CenizaUi::Font(FontSize, true))
										   .ColorAndOpacity_Lambda([this]() { return GetTextColor(); })
										   .Visibility_Lambda([this]()
											   { return HasKeyboardFocus() ? EVisibility::HitTestInvisible : EVisibility::Hidden; })] +
							   SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)[SNew(STextBlock)
									   .Text(Label)
									   .Font(CenizaUi::Font(FontSize))
									   .ColorAndOpacity_Lambda([this]() { return GetTextColor(); })
									   .AutoWrapText(true)] +
							   SHorizontalBox::Slot()
								   .AutoWidth()
								   .VAlign(VAlign_Center)
								   .Padding(16.0f, 0.0f, 0.0f, 0.0f)[MakeArrow(TEXT("<"), -1)] +
							   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(ValueWidth)[SNew(SBorder)
									   .BorderImage(CenizaUi::Solid())
									   .BorderBackgroundColor(CenizaUi::PanelColor)
									   .HAlign(HAlign_Center)
									   .VAlign(VAlign_Center)
									   .Padding(FMargin(8.0f, 6.0f))[SNew(STextBlock)
											   .Text_Lambda([this]() { return GetValueText(); })
											   .Font(CenizaUi::Font(FontSize, true))
											   .ColorAndOpacity(CenizaUi::TextColor)
											   .Justification(ETextJustify::Center)
											   .AutoWrapText(true)]]] +
							   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[MakeArrow(TEXT(">"), 1)]]]];
}

FText SCenizaChoice::GetValueText() const
{
	return Options.IsValidIndex(Selected) ? Options[Selected] : FText::GetEmpty();
}

FSlateColor SCenizaChoice::GetFillColor() const
{
	return HasKeyboardFocus() ? CenizaUi::AccentColor : CenizaUi::ButtonColor;
}

FSlateColor SCenizaChoice::GetTextColor() const
{
	return HasKeyboardFocus() ? CenizaUi::OnAccentColor : CenizaUi::TextColor;
}

void SCenizaChoice::SetSelected(int32 NewSelected)
{
	Selected = Options.Num() > 0 ? FMath::Clamp(NewSelected, 0, Options.Num() - 1) : 0;
}

void SCenizaChoice::Move(int32 Delta)
{
	const int32 Next = Ceniza::StepIndex(Selected, Options.Num(), Delta, bWrap);
	if (Next != Selected)
	{
		Selected = Next;
		const TSharedRef<SCenizaChoice> KeepAlive = SharedThis(this);
		const FOnCenizaChoiceChanged Changed = OnChanged;
		Changed.ExecuteIfBound(Selected);
	}
}

FReply SCenizaChoice::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent)
{
	FSlateApplication& Slate = FSlateApplication::Get();
	const EUINavigation Direction = Slate.GetNavigationDirectionFromKey(KeyEvent);
	if (Direction == EUINavigation::Left)
	{
		Move(-1);
		return FReply::Handled();
	}
	if (Direction == EUINavigation::Right)
	{
		Move(1);
		return FReply::Handled();
	}
	if (!KeyEvent.IsRepeat() && Slate.GetNavigationActionFromKey(KeyEvent) == EUINavigationAction::Accept)
	{
		// Enter or Space: the next value; with no wrapping, a slider at its end goes back to the first.
		const bool bAtEnd = Selected >= Options.Num() - 1;
		Move(bWrap || !bAtEnd ? 1 : -(Options.Num() - 1));
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SCenizaChoice::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		FSlateApplication::Get().SetKeyboardFocus(AsShared(), EFocusCause::Mouse);
		Move(1);
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

void SCenizaChoice::OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	SCompoundWidget::OnMouseEnter(MyGeometry, MouseEvent);
	FSlateApplication::Get().SetKeyboardFocus(AsShared(), EFocusCause::Mouse);
}

FReply SCenizaChoice::OnFocusReceived(const FGeometry& MyGeometry, const FFocusEvent& InFocusEvent)
{
	OnFocused.ExecuteIfBound();
	return FReply::Handled();
}
