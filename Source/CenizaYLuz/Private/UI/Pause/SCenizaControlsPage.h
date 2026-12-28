#pragma once

#include "CoreMinimal.h"

#include "../Kit/SCenizaPage.h"

class SCenizaList;
class STextBlock;

/**
 * The controls, on a panel over the pause: what each thing is done with, on the device in use. It only shows them (they are
 * changed in the settings). Up and down, page up and down, the wheel and the right stick scroll.
 */
class SCenizaControlsPage : public SCenizaPage
{
public:
	SLATE_BEGIN_ARGS(SCenizaControlsPage) {}
	SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	virtual void Handle(Ceniza::EUiCommand Command) override;

private:
	/** Writes the keys of the device in use. */
	void ShowKeys();
	void ConfirmFocused();

	TSharedPtr<SCenizaList> List;
	TArray<TPair<FName, TSharedPtr<STextBlock>>> Keys;
};
