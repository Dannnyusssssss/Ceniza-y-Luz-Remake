#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

/**
 * A menu button that works with mouse, keyboard and gamepad. It takes the keyboard focus (so arrows, the D-pad and the left
 * stick move between buttons) and shows it three ways: an amber fill (or a lighter panel for buttons with their own content),
 * a white frame and a ">" mark. Enter, Space and the gamepad's bottom face button press it; so does a left click.
 *
 * The label is never cut: by default it wraps (a word too long for the button breaks); a single-line button asks for the
 * width of its whole label and, only where the screen cannot give it, draws the label smaller.
 */
class SCenizaButton : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaButton) : _FontSize(24), _bSelected(false), _bEnabled(true), _bSingleLine(false) {}
	SLATE_ARGUMENT(FText, Label)
	SLATE_ARGUMENT(int32, FontSize)
	/** Marks the button as the current choice (a tab): a bar under it, so it never depends on colour. */
	SLATE_ARGUMENT(bool, bSelected)
	SLATE_ARGUMENT(bool, bEnabled)
	/** For buttons laid out by the width of their text (tabs, a row of actions). */
	SLATE_ARGUMENT(bool, bSingleLine)
	SLATE_EVENT(FSimpleDelegate, OnPressed)
	SLATE_EVENT(FSimpleDelegate, OnFocused)
	/** Own content instead of the label (cards). */
	SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void SetLabel(const FText& InLabel) { Label = InLabel; }

	void SetSelected(bool bInSelected) { bSelected = bInSelected; }

	virtual bool SupportsKeyboardFocus() const override { return bEnabled; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent) override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnFocusReceived(const FGeometry& MyGeometry, const FFocusEvent& InFocusEvent) override;

private:
	void Press();
	FSlateColor GetFillColor() const;
	FSlateColor GetTextColor() const;

	FText Label;
	FSimpleDelegate OnPressed;
	FSimpleDelegate OnFocused;
	bool bSelected = false;
	bool bEnabled = true;
	bool bCustomContent = false;
};
