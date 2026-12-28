#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

#include "CenizaKit.h"

/**
 * Anything that can hold the focus of a screen. There is one focus: moving the mouse over an item (a real movement, not a
 * list scrolling under a resting pointer) gives it the same focus the arrows and the gamepad move. Confirm and click both
 * call Activate; the keys themselves are read by the page, not here.
 */
class SCenizaFocusable : public SCompoundWidget
{
public:
	DECLARE_DELEGATE_OneParam(FOnFocusedItem, const TSharedRef<SCenizaFocusable>&);

	virtual bool SupportsKeyboardFocus() const override { return true; }

	/** Confirm (key or button) or a click. */
	virtual void Activate() {}

	/** Left (-1) or right (+1). True if the item used it (a selector); false lets the focus move to the next column. */
	virtual bool HandleSide(int32 Step) { return false; }

	/** Held down by a key or the mouse: it looks pressed. */
	void SetHeld(bool bInHeld);

	bool IsHeld() const { return bHeld; }

	/** What the action bar says Confirm does on this item: an empty text hides the hint. */
	void SetConfirmHint(const FText& Hint) { ConfirmHint = Hint; }

	/** Unset: the screen's own word for Confirm. */
	virtual TOptional<FText> GetConfirmHint() const { return ConfirmHint; }

	/** The list that holds the item scrolls it into view. */
	FOnFocusedItem OnItemFocused;

	/** The screen says what the focused item is about. */
	FSimpleDelegate OnFocusArrived;

	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;
	virtual FReply OnFocusReceived(const FGeometry& MyGeometry, const FFocusEvent& InFocusEvent) override;
	virtual void OnFocusLost(const FFocusEvent& InFocusEvent) override;

protected:
	/** A click at a point; an item with parts (arrows) looks at where. */
	virtual void Click(const FPointerEvent& MouseEvent) { Activate(); }

	virtual void OnHeldOrFocusChanged() {}
	/** The focus came or went: items animate it. */
	virtual void OnFocusChanged(bool bFocused) {}

	FCenizaKit Kit;

private:
	TOptional<FText> ConfirmHint;
	bool bHeld = false;
};
