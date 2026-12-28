#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "../Kit/CenizaKit.h"

/**
 * A discreet line at the top right of the title, over its veil, for a few seconds: on the later starts, the reminder of the
 * notice accepted on the first one. It takes no input and no focus, and moves nothing.
 */
class SCenizaReminder : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaReminder) {}
	/** True while the screen it belongs to is the one in view. */
	SLATE_ATTRIBUTE(bool, InView)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void Show(const FCenizaKit& Kit, const FText& Words);
	void Hide();

private:
	EActiveTimerReturnType Count(double CurrentTime, float DeltaTime);

	TAttribute<bool> InView;
	/** Seconds already shown. */
	float Shown = 0.0f;
	bool bTimer = false;
	bool bUp = false;
};
