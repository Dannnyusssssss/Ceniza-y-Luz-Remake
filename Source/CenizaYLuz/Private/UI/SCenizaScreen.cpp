#include "SCenizaScreen.h"

#include "Framework/Application/SlateApplication.h"
#include "SCenizaScrollBar.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"

void SCenizaScreen::Construct(const FArguments& InArgs)
{
	OnBack = InArgs._OnBack;
	OnKey = InArgs._OnKey;

	FLinearColor Backdrop = CenizaUi::Backdrop;
	if (InArgs._bTransparent)
	{
		Backdrop.A = 0.82f;
	}

	EVerticalAlignment Vertical = InArgs._bFillHeight ? VAlign_Fill : VAlign_Center;
	if (InArgs._bAnchorBottom)
	{
		Vertical = VAlign_Bottom;
		Backdrop.A = 0.0f;
	}

	TSharedRef<SWidget> Content = InArgs._Content.Widget;
	if (!InArgs._bFillHeight)
	{
		Content = SAssignNew(Scroll, SScrollBox)
					  .ScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll)
					  .ScrollBarStyle(&CenizaUi::ScrollBarStyle())
					  .ScrollBarThickness(FVector2D(SCenizaScrollBar::Thickness, SCenizaScrollBar::Thickness)) +
				  SScrollBox::Slot()[InArgs._Content.Widget];
	}

	ChildSlot[SNew(SBorder)
			.BorderImage(CenizaUi::Solid())
			.BorderBackgroundColor(Backdrop)
			.HAlign(HAlign_Center)
			.VAlign(Vertical)
			.Padding(FMargin(48.0f, 32.0f))[SNew(SBox).MaxDesiredWidth(InArgs._MaxWidth)[Content]]];
}

void SCenizaScreen::ScrollToFoot()
{
	if (Scroll.IsValid())
	{
		Scroll->ScrollToEnd();
	}
}

FReply SCenizaScreen::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent)
{
	if (OnKey.IsBound() && !KeyEvent.IsRepeat())
	{
		const FReply Reply = OnKey.Execute(MyGeometry, KeyEvent);
		if (Reply.IsEventHandled())
		{
			return Reply;
		}
	}
	if (OnBack.IsBound() && !KeyEvent.IsRepeat() &&
		FSlateApplication::Get().GetNavigationActionFromKey(KeyEvent) == EUINavigationAction::Back)
	{
		OnBack.Execute();
		return FReply::Handled();
	}
	if (Scroll.IsValid())
	{
		constexpr float PageShare = 0.6f;
		const FKey Key = KeyEvent.GetKey();
		const bool bDown = Key == EKeys::PageDown || Key == EKeys::Gamepad_RightStick_Down;
		const bool bUp = Key == EKeys::PageUp || Key == EKeys::Gamepad_RightStick_Up;
		if (bDown || bUp)
		{
			const float Page = Scroll->GetCachedGeometry().GetLocalSize().Y * PageShare;
			const float Wanted = Scroll->GetScrollOffset() + (bDown ? Page : -Page);
			Scroll->SetScrollOffset(FMath::Clamp(Wanted, 0.0f, Scroll->GetScrollOffsetOfEnd()));
			return FReply::Handled();
		}
	}
	return FReply::Unhandled();
}
