#pragma once

#include "CoreMinimal.h"

#include "../Kit/SCenizaPage.h"

/**
 * The defeat: calm words over the dimmed scene, and two choices with the focus on trying again. It fades in slowly (at once
 * with "Reduce motion"); the host takes no choice until a moment has passed.
 */
class SCenizaDeathPage : public SCenizaPage
{
public:
	SLATE_BEGIN_ARGS(SCenizaDeathPage) : _Arena(false) {}
	/** The defeat was in the practice arena: the wave starts over. */
	SLATE_ARGUMENT(bool, Arena)
	SLATE_EVENT(FSimpleDelegate, OnRetry)
	SLATE_EVENT(FSimpleDelegate, OnToStart)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	/** The card and its bar step aside under a question, so two boxes are never seen one over the other. */
	virtual void SetCovered(bool bCovered) override;

protected:
	virtual CenizaUi::FMotion GetPageMotion() const override;

private:
	void ConfirmFocused();

	TSharedPtr<SWidget> Front;
};
