#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

#include "SCenizaRowButton.h"

class SImage;

/**
 * A row with a value between two arrows: left and right (keys, stick or a click on an arrow) change it. It stops at both
 * ends, where the arrow dims. The room of the widest value is always taken, so the arrows do not move.
 */
class SCenizaSelector : public SCenizaRowButton
{
public:
	DECLARE_DELEGATE_OneParam(FOnValueChosen, int32);

	SLATE_BEGIN_ARGS(SCenizaSelector) : _Index(0), _Card(false), _OverScene(false), _ConfirmCycles(false) {}
	SLATE_ARGUMENT(FText, Label)
	SLATE_ARGUMENT(TArray<FText>, Values)
	SLATE_ARGUMENT(int32, Index)
	SLATE_ARGUMENT(bool, Card)
	SLATE_ARGUMENT(bool, OverScene)
	/** Confirm (or a click on the words) moves to the next value, going round. */
	SLATE_ARGUMENT(bool, ConfirmCycles)
	SLATE_EVENT(FOnValueChosen, OnChanged)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	virtual bool HandleSide(int32 Step) override;
	virtual void Activate() override;
	virtual TOptional<FText> GetConfirmHint() const override;

	int32 GetIndex() const { return Index; }

protected:
	virtual void Click(const FPointerEvent& MouseEvent) override;

private:
	FText GetValue() const;
	FSlateColor GetArrowColor(int32 Step) const;

	TArray<FText> Values;
	FOnValueChosen OnChanged;
	TSharedPtr<SImage> Previous;
	TSharedPtr<SImage> Next;
	int32 Index = 0;
	bool bConfirmCycles = false;
};
