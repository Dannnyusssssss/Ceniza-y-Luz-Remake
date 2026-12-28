#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "../Kit/SCenizaPage.h"

/**
 * Development only: every piece of the kit and every state on one screen, over whatever the game is showing, to look at
 * them and to capture them (./Scripts/capture.ps1 -Interface). Its words are written here, not in the texts table, so
 * none of them ships.
 */
class SCenizaTestPage : public SCenizaPage
{
public:
	SLATE_BEGIN_ARGS(SCenizaTestPage) {}
	SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_EVENT(FSimpleDelegate, OnOpenModal)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	/** The sample question: "No" starts with the focus. */
	static TSharedRef<SCenizaPage> MakeSampleModal(const FCenizaKit& Kit, FSimpleDelegate OnClose);

private:
	/** Column 1: the pieces that take the focus, over the veil. */
	TSharedRef<SWidget> MakeMenuColumn(const FSimpleDelegate& OnOpenModal);
	/** Column 2: one row in each state, and the key icons. */
	TSharedRef<SWidget> MakeStatesColumn();
	/** Column 3: the seven text styles, the zone accents and a long list. */
	TSharedRef<SWidget> MakeTypeColumn();
	void ConfirmFocused();
};

#endif
