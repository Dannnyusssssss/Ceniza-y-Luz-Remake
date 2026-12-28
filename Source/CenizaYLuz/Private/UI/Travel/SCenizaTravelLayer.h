#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "../Kit/CenizaKit.h"

class STextBlock;

/** What the travel card says. */
struct FCenizaTravelCardText
{
	/** Empty from the menu: there is nowhere to come from. */
	FText Origin;
	/** Empty with nothing to read (the arena, back to the title). */
	FText Destination;
	/** The short objective; empty if there is none that fits. */
	FText Objective;
	/** The destination's zone, for its accent. */
	FName Zone;
};

/**
 * The top layer of a journey: the ink that closes over the screen and the card on it. The card is whole and
 * still before the level changes, so a blocked game still shows every word. It is never ink with no text.
 */
class SCenizaTravelLayer : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaTravelLayer) : _Cover(1.0f), _CardAlpha(1.0f), _Thread(1.0f), _CanSkip(false), _Failed(false) {}
	SLATE_ATTRIBUTE(float, Cover)
	SLATE_ATTRIBUTE(float, CardAlpha)
	SLATE_ATTRIBUTE(float, Thread)
	SLATE_ATTRIBUTE(bool, CanSkip)
	SLATE_ATTRIBUTE(bool, Failed)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& Kit, const FCenizaTravelCardText& Card);

	/** What the card says when the destination cannot be opened, instead of the way. */
	void SetFailureMessage(const FText& Message);

#if !UE_BUILD_SHIPPING
	/** Development: the card whole and still, for pictures. */
	void DebugHold(bool bFailed)
	{
		Cover = 1.0f;
		CardAlpha = 1.0f;
		Thread = 1.0f;
		CanSkip = true;
		Failed = bFailed;
	}
#endif

private:
	TSharedRef<SWidget> MakeWay(const FCenizaKit& Kit, const FCenizaTravelCardText& Card);
	TSharedRef<SWidget> MakeFooter(const FCenizaKit& Kit);

	TAttribute<float> Cover;
	TAttribute<float> CardAlpha;
	TAttribute<float> Thread;
	TAttribute<bool> CanSkip;
	TAttribute<bool> Failed;
	TSharedPtr<STextBlock> Failure;
};
