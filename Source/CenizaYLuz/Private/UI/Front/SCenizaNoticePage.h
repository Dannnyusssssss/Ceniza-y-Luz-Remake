#pragma once

#include "CoreMinimal.h"

#include "CenizaSettings.h"

#include "../Kit/SCenizaPage.h"

class SCenizaSelector;

/**
 * The notice of the first start, over the scene: content and photosensitivity, with the three accessibility settings that
 * matter before anything else. They apply as they are chosen. It waits for the player, with the focus on the button that
 * goes on; the words scroll if they do not fit. Opened again from the settings, it can also be left with Back.
 */
class SCenizaNoticePage : public SCenizaPage
{
public:
	SLATE_BEGIN_ARGS(SCenizaNoticePage) {}
	SLATE_EVENT(FSimpleDelegate, OnAccepted)
	/** Set when it is read again: Back closes it. */
	SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

private:
	/** The settings in the order of their rows. */
	enum class ERow : uint8
	{
		ReduceFlashing,
		ReduceMotion,
		TextSize,
	};

	void Build();
	TSharedRef<SCenizaSelector> MakeSelector(ERow Row, const FText& Label, const TArray<FText>& Values, int32 Index);
	void Choose(ERow Row, int32 Value);
	void ConfirmFocused();
	/** The text size changed: the screen is built again, keeping the focus on its row. */
	EActiveTimerReturnType Rebuild(double CurrentTime, float DeltaTime);

	FSimpleDelegate OnAccepted;
	FSimpleDelegate OnClose;
	TSharedPtr<SCenizaSelector> SizeSelector;
	bool bRebuildPending = false;
};
