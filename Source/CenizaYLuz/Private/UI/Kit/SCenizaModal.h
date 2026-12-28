#pragma once

#include "CoreMinimal.h"

#include "SCenizaPage.h"

/** One answer of a modal question. */
struct FCenizaModalChoice
{
	FText Label;
	bool bDangerous = false;
	FSimpleDelegate OnChosen;
};

/**
 * A question over whatever is on screen: it dims the rest, holds the focus and closes with Back. The screen says which
 * answer starts with the focus (for something that cannot be undone, the one that does nothing).
 */
class SCenizaModal : public SCenizaPage
{
public:
	SLATE_BEGIN_ARGS(SCenizaModal) : _InitialChoice(0) {}
	SLATE_ARGUMENT(FText, Title)
	SLATE_ARGUMENT(FText, Message)
	SLATE_ARGUMENT(TArray<FCenizaModalChoice>, Choices)
	SLATE_ARGUMENT(int32, InitialChoice)
	/** The words of the two hints under the question. */
	SLATE_ARGUMENT(FText, ConfirmHint)
	SLATE_ARGUMENT(FText, BackHint)
	SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

private:
	void ConfirmFocused();
};
