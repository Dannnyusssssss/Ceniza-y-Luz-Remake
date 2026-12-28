#pragma once

#include "CoreMinimal.h"

#include "CenizaSettings.h"

#include "../Kit/SCenizaPage.h"

class SCenizaSelector;

/**
 * The notice of the first start, over the scene: content and photosensitivity, with the three accessibility settings that
 * matter before anything else. They apply as they are chosen. It waits for the player, with the focus on the button that
 * goes on; the words scroll if they do not fit.
 */
class SCenizaNoticePage : public SCenizaPage
{
public:
	SLATE_BEGIN_ARGS(SCenizaNoticePage) {}
	SLATE_EVENT(FSimpleDelegate, OnAccepted)
	/** A setting changed: the host applies what the screens themselves do not. */
	SLATE_EVENT(FSimpleDelegate, OnSettingsChanged)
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
	FSimpleDelegate OnSettingsChanged;
	TSharedPtr<SCenizaSelector> SizeSelector;
	bool bRebuildPending = false;
};

/** The short notice of the later starts: one sentence, gone after a few seconds or with any key or button. */
class SCenizaBriefNoticePage : public SCenizaPage
{
public:
	SLATE_BEGIN_ARGS(SCenizaBriefNoticePage) {}
	SLATE_EVENT(FSimpleDelegate, OnDone)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	virtual bool TakesAnyKey() const override { return true; }
	virtual void Handle(Ceniza::EUiCommand Command) override { Finish(); }
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
	EActiveTimerReturnType Count(double CurrentTime, float DeltaTime);
	void Finish();

	FSimpleDelegate OnDone;
	float Shown = 0.0f;
};
