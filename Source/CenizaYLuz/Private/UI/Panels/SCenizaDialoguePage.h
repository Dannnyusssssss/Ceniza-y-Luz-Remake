#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

#include "../Kit/SCenizaPage.h"
#include "CenizaPanelViews.h"

class STextBlock;

/**
 * A conversation or a sign, at the bottom of the screen: the speaker's name, up to three lines that appear letter by letter
 * in their final places, and what Confirm does. The whole panel is one target. It never moves on by itself.
 */
class SCenizaDialoguePage : public SCenizaPage
{
public:
	/** Characters of the page that are on screen now. */
	DECLARE_DELEGATE_RetVal(int32, FGetShown);

	/** Widest line of text, in design pixels. */
	static constexpr float LineWidth = 1100.0f;

	SLATE_BEGIN_ARGS(SCenizaDialoguePage) {}
	SLATE_EVENT(FSimpleDelegate, OnAdvance)
	SLATE_EVENT(FSimpleDelegate, OnBack)
	/** A key of the game (the interaction one). True if it was used. */
	SLATE_EVENT(FCenizaPanelKey, OnKey)
	SLATE_EVENT(FGetShown, OnGetShown)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	/** Draws a new page of text. */
	void Refresh(const FCenizaDialogueView& View);

	/** The text asked to be whole at once. */
	void UpdateShown();

	virtual bool HandleKey(const FKeyEvent& Event) override;

private:
	EActiveTimerReturnType Reveal(double CurrentTime, float DeltaTime);
	int32 GetLength() const;

	FSimpleDelegate OnAdvance;
	FCenizaPanelKey OnKey;
	FGetShown OnGetShown;
	TArray<FString> Lines;
	TArray<TSharedRef<STextBlock>> Blocks;
	int32 Shown = 0;
	bool bRevealing = false;
};
