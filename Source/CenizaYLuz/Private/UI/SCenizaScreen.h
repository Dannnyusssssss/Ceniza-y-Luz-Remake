#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "CenizaUiStyle.h"

/**
 * The frame of every screen: a dark backdrop over the whole window with the content centred in a column. It never takes
 * the focus itself; the buttons inside do. The Back action (Escape, the gamepad's right face button) calls OnBack if the screen
 * has one, and keys the buttons did not use end up here, so a screen never traps the player.
 */
class SCenizaScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaScreen) : _MaxWidth(CenizaUi::ColumnWidth), _bTransparent(false), _bFillHeight(false) {}
	SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_ARGUMENT(float, MaxWidth)
	/** A dialog over another screen: the backdrop lets the screen below show through, dimmed. */
	SLATE_ARGUMENT(bool, bTransparent)
	/** The content takes the whole height (a screen with a scrolling list). */
	SLATE_ARGUMENT(bool, bFillHeight)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** The widget that gets the focus when the screen opens. */
	void SetDefaultFocus(const TSharedPtr<SWidget>& Widget) { DefaultFocus = Widget; }

	TSharedPtr<SWidget> GetDefaultFocus() const { return DefaultFocus.Pin(); }

	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent) override;

private:
	FSimpleDelegate OnBack;
	TWeakPtr<SWidget> DefaultFocus;
};
