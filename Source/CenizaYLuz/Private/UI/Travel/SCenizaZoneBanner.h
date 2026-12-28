#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "../Kit/CenizaKit.h"

/**
 * The name of a zone on arriving: at 22 % of the height, over its veil, with its thread and its subtitle. It
 * takes no input. The journey says how strong it is and how far its threads have grown.
 */
class SCenizaZoneBanner : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaZoneBanner) : _Alpha(1.0f), _Growth(1.0f) {}
	SLATE_ARGUMENT(FName, Zone)
	SLATE_ARGUMENT(FText, Name)
	SLATE_ARGUMENT(FText, Subtitle)
	SLATE_ATTRIBUTE(float, Alpha)
	SLATE_ATTRIBUTE(float, Growth)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& Kit);

private:
	TAttribute<float> Alpha;
};
