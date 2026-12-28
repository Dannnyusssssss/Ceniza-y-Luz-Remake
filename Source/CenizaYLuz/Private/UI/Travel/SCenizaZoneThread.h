#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

#include "../CenizaUiStyle.h"

/** The gesture the threads of a zone's name make. */
enum class ECenizaZoneGesture : uint8
{
	/** A warm trace with a tip of ember (Lumbre). */
	Ember,
	/** Three fireflies that settle once on the thread (Bosque). */
	Fireflies,
	/** The trace doubles once, like an echo, and joins (Ciénaga). */
	Echo,
	/** Three faceted segments that line up (Cueva). */
	Facets,
	/** The plain thread. */
	Plain,
};

/** What a zone looks like in the journey: its one accent and its gesture. */
struct FCenizaZoneLook
{
	FLinearColor Accent;
	ECenizaZoneGesture Gesture = ECenizaZoneGesture::Plain;
};

namespace CenizaTravelUi
{
	FCenizaZoneLook LookOf(FName Zone);
} // namespace CenizaTravelUi

/**
 * The thread under the name of a zone: two halves that grow from the sides and join in a spark, with the gesture of the zone.
 * With bStill it is drawn finished, keeping what tells the gesture apart. Nothing blinks.
 */
class SCenizaZoneThread : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaZoneThread) : _Growth(1.0f), _Still(false), _Width(640.0f) {}
	SLATE_ARGUMENT(FCenizaZoneLook, Look)
	/** 0 to 1. */
	SLATE_ATTRIBUTE(float, Growth)
	/** "Reduce motion". */
	SLATE_ARGUMENT(bool, Still)
	SLATE_ARGUMENT(float, Width)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FCenizaZoneLook Look;
	TAttribute<float> Growth;
	float Width = 640.0f;
	bool bStill = false;
};
