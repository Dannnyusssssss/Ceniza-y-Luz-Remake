#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

DECLARE_DELEGATE_OneParam(FOnCenizaChoiceChanged, int32);

/**
 * A settings row: a label and a list of values to choose from ("< value >"). Left and Right (arrows, D-pad, left stick) change the
 * value, Enter, Space or a click on the row go to the next one (a yes/no row just flips), and the small arrows work with the
 * mouse. It shows the keyboard focus like SCenizaButton. Sliders are rows with a list of steps.
 */
class SCenizaChoice : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaChoice) : _Selected(0), _bWrap(true), _FontSize(24) {}
	SLATE_ARGUMENT(FText, Label)
	SLATE_ARGUMENT(TArray<FText>, Options)
	SLATE_ARGUMENT(int32, Selected)
	/** Going past the last value returns to the first (and the other way). Sliders stop at the ends instead. */
	SLATE_ARGUMENT(bool, bWrap)
	SLATE_ARGUMENT(int32, FontSize)
	SLATE_EVENT(FOnCenizaChoiceChanged, OnChanged)
	SLATE_EVENT(FSimpleDelegate, OnFocused)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	int32 GetSelected() const { return Selected; }

	/** Sets the value without telling anyone. */
	void SetSelected(int32 NewSelected);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent) override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnFocusReceived(const FGeometry& MyGeometry, const FFocusEvent& InFocusEvent) override;

private:
	void Move(int32 Delta);
	FSlateColor GetFillColor() const;
	FSlateColor GetTextColor() const;
	FText GetValueText() const;

	FText Label;
	TArray<FText> Options;
	int32 Selected = 0;
	bool bWrap = true;
	FOnCenizaChoiceChanged OnChanged;
	FSimpleDelegate OnFocused;
};
