#include "SCenizaFocusable.h"

#include "Framework/Application/SlateApplication.h"

void SCenizaFocusable::SetHeld(bool bInHeld)
{
	if (bHeld != bInHeld)
	{
		bHeld = bInHeld;
		OnHeldOrFocusChanged();
	}
}

FReply SCenizaFocusable::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	// The input reader has already seen this event: the device is the mouse only if the pointer really moved.
	if (Kit.Device.IsValid() && Kit.Device->Get() == Ceniza::EUiDevice::Mouse && !HasKeyboardFocus())
	{
		FSlateApplication::Get().SetKeyboardFocus(AsShared(), EFocusCause::Mouse);
	}
	return FReply::Unhandled();
}

FReply SCenizaFocusable::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Handled();
	}
	SetHeld(true);
	return FReply::Handled().CaptureMouse(AsShared()).SetUserFocus(AsShared(), EFocusCause::Mouse);
}

FReply SCenizaFocusable::OnMouseButtonDoubleClick(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	// Two quick clicks are two clicks.
	return OnMouseButtonDown(MyGeometry, MouseEvent);
}

FReply SCenizaFocusable::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton || !HasMouseCapture())
	{
		return FReply::Handled();
	}
	SetHeld(false);
	if (MyGeometry.IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
	{
		// The action may close the screen this item is on: keep it alive until it returns.
		const TSharedRef<SWidget> KeepAlive = AsShared();
		Click(MouseEvent);
	}
	return FReply::Handled().ReleaseMouseCapture();
}

void SCenizaFocusable::OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
	SetHeld(false);
}

FReply SCenizaFocusable::OnFocusReceived(const FGeometry& MyGeometry, const FFocusEvent& InFocusEvent)
{
	OnFocusChanged(true);
	OnItemFocused.ExecuteIfBound(SharedThis(this));
	OnFocusArrived.ExecuteIfBound();
	return FReply::Handled();
}

void SCenizaFocusable::OnFocusLost(const FFocusEvent& InFocusEvent)
{
	bHeld = false;
	OnFocusChanged(false);
}
