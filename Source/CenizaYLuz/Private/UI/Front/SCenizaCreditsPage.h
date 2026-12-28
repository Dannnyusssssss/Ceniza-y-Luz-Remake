#pragma once

#include "CoreMinimal.h"

#include "../Kit/SCenizaPage.h"

/**
 * The credits, on a panel over the scene: who made the game, the engine's notice and where the licences are. It only shows
 * text: it opens no file and follows no link. Up and down (and page up and down, the wheel and the right stick) scroll.
 */
class SCenizaCreditsPage : public SCenizaPage
{
public:
	SLATE_BEGIN_ARGS(SCenizaCreditsPage) {}
	SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	virtual void Handle(Ceniza::EUiCommand Command) override;

private:
	void ConfirmFocused();
};
