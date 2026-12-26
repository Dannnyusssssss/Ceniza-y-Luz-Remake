#pragma once

#include "CoreMinimal.h"
#include "Widgets/Layout/SScrollBar.h"

/**
 * The scroll bar beside a list of the menus: wide, light on a near-black track (over 3:1) and shown whenever the content does
 * not fit. It is for the mouse: dragging it or turning the wheel over it never takes the focus from the button that has it, so
 * the keyboard and the gamepad go on where they were.
 */
class SCenizaScrollBar : public SScrollBar
{
public:
	/** Width of the bar, in design pixels. */
	static constexpr float Thickness = 16.0f;

	/** Turns of the wheel over the bar go to this (positive is up). */
	DECLARE_DELEGATE_OneParam(FOnWheel, float);
	FOnWheel OnWheel;

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
};
