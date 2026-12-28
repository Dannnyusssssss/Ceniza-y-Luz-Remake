#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

/**
 * The plain Tinta, with two threads, that covers the screen when the title scene appears and fades away to show it: the
 * player never sees the level coming in. It takes no input.
 */
class SCenizaBootFade : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaBootFade) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Covers the screen again and fades from there. */
	void Play();

private:
	EActiveTimerReturnType Advance(double CurrentTime, float DeltaTime);

	/** Seconds of fade already shown. */
	float Elapsed = 0.0f;
	/** Frames to stay opaque first: the scene behind may not be drawn yet. */
	int32 HeldFrames = 0;
	bool bPlaying = false;
};
