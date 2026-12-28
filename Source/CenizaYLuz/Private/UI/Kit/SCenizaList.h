#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "../CenizaUiStyle.h"

class SCenizaFocusable;
class SScrollBox;

/**
 * A vertical list that scrolls. While there is more than fits, its bar is always there, and the ends with more beyond fade
 * into the background under an arrow. The focused item is always scrolled wholly into view.
 */
class SCenizaList : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaList) : _OverScene(false) {}
	/** It sits on a veil over the 3D scene, not on a panel: its ends darken softly, with no hard sides. */
	SLATE_ARGUMENT(bool, OverScene)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Adds anything at the end. */
	void Add(const TSharedRef<SWidget>& Widget, const FMargin& Padding = FMargin(0.0f));

	/** Adds an item that the list scrolls to when it gets the focus. */
	void AddItem(const TSharedRef<SCenizaFocusable>& Item, const FMargin& Padding = FMargin(0.0f));

	/** A step of most of a page, down (+1) or up (-1). */
	void ScrollPage(int32 Direction);

	/** A short step, down (+1) or up (-1), for a list with a single item to hold the focus. */
	void ScrollStep(int32 Direction);

	/** Where the list is scrolled to, to come back to it when the screen is built again. */
	float GetScrollOffset() const;
	void SetScrollOffset(float Offset);

	/** True while there is more than fits (its bar is on screen). */
	bool NeedsScrollBar() const;

	/** Takes everything out of the list. */
	void Empty();

	/** Scrolls the item wholly into view now and over the next frames, for when it or what is above it is still growing. */
	void BringIntoView(const TSharedRef<SCenizaFocusable>& Item);

	/** Binds the item to scroll into view on focus, keeping any binding it already had. */
	void Show(const TSharedRef<SCenizaFocusable>& Item);

	/** It only ticks for the few frames after an item gets the focus (see BringIntoView). */
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
	/** Where the thumb is on a track of this height; false if everything fits. */
	bool GetThumb(float Height, float& OutTop, float& OutLength) const;
	/** Scrolls so the thumb's centre is at this height. */
	void DragTo(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent);
	/** Scrolls the item wholly into view, clear of the fades. */
	void Reveal(const TSharedRef<SCenizaFocusable>& Item);
	/** The fade of one end and the plain band where its arrow sits. */
	void PaintEnd(FSlateWindowElementList& OutDrawElements, int32 Layer, const FGeometry& AllottedGeometry, const FVector2f& View,
		bool bAtTop, float Opacity) const;

	TSharedPtr<SScrollBox> Scroll;
	/** The item that got the focus, and the frames it still has to be brought into view. */
	TWeakPtr<SCenizaFocusable> Revealing;
	int32 RevealFrames = 0;
	bool bOverScene = false;
};
