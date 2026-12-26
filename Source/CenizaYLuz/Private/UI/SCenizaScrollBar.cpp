#include "SCenizaScrollBar.h"

#include "Framework/Application/SlateApplication.h"

FReply SCenizaScrollBar::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	FReply Reply = SScrollBar::OnMouseButtonDown(MyGeometry, MouseEvent);
	if (Reply.IsEventHandled())
	{
		Reply.CancelFocusRequest();
		// Asked for by name, or the click would hand the focus to whatever holds the screen.
		const TSharedPtr<SWidget> Held = FSlateApplication::Get().GetKeyboardFocusedWidget();
		if (Held.IsValid())
		{
			Reply.SetUserFocus(Held.ToSharedRef(), EFocusCause::SetDirectly);
		}
	}
	return Reply;
}

FReply SCenizaScrollBar::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (OnWheel.IsBound() && IsNeeded())
	{
		OnWheel.Execute(MouseEvent.GetWheelDelta());
		return FReply::Handled();
	}
	return FReply::Unhandled();
}
