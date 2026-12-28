#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

#include "SCenizaFocusable.h"

/** How a button or row looks. The focus is shown four ways: mark, position, outline and lightness. */
enum class ECenizaRowState : uint8
{
	Rest,
	Focus,
	Pressed,
	Unavailable,
	UnavailableFocus,
	DangerFocus,
};

/**
 * A button or list row; the whole row is the target.
 * Unavailable: it keeps the focus, shows a lock and says why while focused. Dangerous: a warning sign while focused.
 * OverScene: it sits on a veil over the 3D scene, so its text carries a shadow and never uses the dim colour of panels.
 */
class SCenizaRowButton : public SCenizaFocusable
{
public:
	SLATE_BEGIN_ARGS(SCenizaRowButton) : _Unavailable(false), _Dangerous(false), _Card(false), _OverScene(false) {}
	SLATE_ARGUMENT(FText, Label)
	/** Why it is not available. */
	SLATE_ARGUMENT(FText, Reason)
	SLATE_ARGUMENT(bool, Unavailable)
	SLATE_ARGUMENT(bool, Dangerous)
	/** Rests on its own background (a row or card inside a panel). */
	SLATE_ARGUMENT(bool, Card)
	SLATE_ARGUMENT(bool, OverScene)
	/** Shows one state for good and takes no focus (samples of the states). */
	SLATE_ARGUMENT(TOptional<ECenizaRowState>, Preview)
	/** A drawing at the left end. */
	SLATE_NAMED_SLOT(FArguments, Leading)
	/** Something at the right end (a value). */
	SLATE_NAMED_SLOT(FArguments, Trailing)
	/** Something under the words, across the row. */
	SLATE_NAMED_SLOT(FArguments, Below)
	SLATE_EVENT(FSimpleDelegate, OnPressed)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	virtual bool SupportsKeyboardFocus() const override { return !Preview.IsSet(); }

	virtual void Activate() override;

	/** Nothing to confirm on a row that is not available. */
	virtual TOptional<FText> GetConfirmHint() const override;

	ECenizaRowState GetState() const;

	/** The colour of the row's words in its current state. */
	FSlateColor GetTextColor() const;

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

protected:
	virtual void OnFocusChanged(bool bFocused) override;

private:
	bool IsOnPlate() const;
	TOptional<FSlateRenderTransform> GetShift() const;

	FSimpleDelegate OnPressed;
	TOptional<ECenizaRowState> Preview;
	bool bUnavailable = false;
	bool bDangerous = false;
	bool bCard = false;
	bool bOverScene = false;
	/** When the focus came or went, in real seconds: the content slides aside from then. */
	double FocusChangedAt = -1.0;
};
