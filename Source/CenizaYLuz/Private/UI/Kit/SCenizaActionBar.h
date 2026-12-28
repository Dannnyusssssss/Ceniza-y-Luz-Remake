#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "SCenizaActionIcon.h"

/** One hint of the action bar; clicking it does the same as its key (the visible "Back" of the mouse). */
struct FCenizaBarAction
{
	ECenizaPrompt Prompt = ECenizaPrompt::Confirm;
	FText Label;
	FSimpleDelegate OnClicked;
	/** Words that follow the screen (what Confirm does where the focus is), over Label. Empty: the hint is not shown. */
	TAttribute<FText> LiveLabel;
};

/**
 * The hints at the bottom right: at most four, always in the order confirm, secondary, tabs, back. They wrap to a second
 * line rather than shrink. They are not items: the focus never goes to them.
 */
class SCenizaActionBar : public SCompoundWidget
{
public:
	static constexpr int32 MaxActions = 4;

	SLATE_BEGIN_ARGS(SCenizaActionBar) : _LineWidth(0.0f) {}
	SLATE_ARGUMENT(TArray<FCenizaBarAction>, Actions)
	/**
	 * Widest the line gets before wrapping, for a bar tucked in a corner (its own width is then what it needs). 0: the width
	 * it is given.
	 */
	SLATE_ARGUMENT(float, LineWidth)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

private:
	TArray<FCenizaBarAction> Actions;
};
