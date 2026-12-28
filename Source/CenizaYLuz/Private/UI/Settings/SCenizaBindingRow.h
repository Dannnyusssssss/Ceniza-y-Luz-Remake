#pragma once

#include "CoreMinimal.h"

#include "CenizaInputBindings.h"

#include "../Kit/SCenizaRowButton.h"

class STextBlock;

/**
 * One action of the controls: its name and a box for each key or button it can have (the first two for keyboard and mouse,
 * the last two for the gamepad). Left and right choose a box; Confirm or a click asks for its new key.
 */
class SCenizaBindingRow : public SCenizaRowButton
{
public:
	SLATE_BEGIN_ARGS(SCenizaBindingRow) : _Action(Ceniza::EGameAction::Count) {}
	SLATE_ARGUMENT(FText, Label)
	SLATE_ARGUMENT(Ceniza::EGameAction, Action)
	SLATE_EVENT(FSimpleDelegate, OnCapture)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	/** Writes the keys of each box. Capturing: the box that waits for its key, or INDEX_NONE. */
	void Refresh(const Ceniza::FInputBindings& Bindings, int32 Capturing);

	Ceniza::EGameAction GetAction() const { return Action; }

	/** The box chosen. */
	int32 GetSlot() const { return Slot; }

	virtual bool HandleSide(int32 Step) override;
	virtual TOptional<FText> GetConfirmHint() const override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

protected:
	virtual void Click(const FPointerEvent& MouseEvent) override;
	virtual void OnFocusChanged(bool bFocused) override;

private:
	TSharedRef<SWidget> MakeBoxes();
	/** The box under a point, or INDEX_NONE. */
	int32 FindBox(const FVector2D& At) const;

	Ceniza::EGameAction Action = Ceniza::EGameAction::Count;
	TSharedPtr<SWidget> Boxes[Ceniza::BindingSlotCount];
	TSharedPtr<STextBlock> Words[Ceniza::BindingSlotCount];
	int32 Slot = 0;
	bool bCapturing = false;
};
