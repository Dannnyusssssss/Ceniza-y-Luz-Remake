#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "CenizaUiStyle.h"

class SScrollBox;

/**
 * The frame of every screen: a dark backdrop over the whole window with the content centred in a column. It never takes
 * the focus itself; the buttons inside do. The Back action (Escape, the gamepad's right face button) calls OnBack if the screen
 * has one, and keys the buttons did not use end up here, so a screen never traps the player.
 * Content taller than the window (large text) scrolls: with the focus, the wheel, Page Up / Page Down or the right stick.
 */
class SCenizaScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaScreen) : _MaxWidth(CenizaUi::ColumnWidth), _bTransparent(false), _bFillHeight(false), _bAnchorBottom(false) {}
	SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_EVENT(FSimpleDelegate, OnBack)
	/** Keys the buttons did not use, before Back (the keys of a conversation or of the inventory). */
	SLATE_EVENT(FOnKeyDown, OnKey)
	SLATE_ARGUMENT(float, MaxWidth)
	/** A dialog over another screen: the backdrop lets the screen below show through, dimmed. */
	SLATE_ARGUMENT(bool, bTransparent)
	/** The content takes the whole height (a screen with a scrolling list). */
	SLATE_ARGUMENT(bool, bFillHeight)
	/** A box at the foot of the window, over the game (dialogues and signs). */
	SLATE_ARGUMENT(bool, bAnchorBottom)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** The widget that gets the focus when the screen opens. */
	void SetDefaultFocus(const TSharedPtr<SWidget>& Widget) { DefaultFocus = Widget; }

	TSharedPtr<SWidget> GetDefaultFocus() const { return DefaultFocus.Pin(); }

	/** With large text the content can be taller than the window: it scrolls to the foot (the last button does this). */
	void ScrollToFoot();

	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent) override;

private:
	FSimpleDelegate OnBack;
	FOnKeyDown OnKey;
	TWeakPtr<SWidget> DefaultFocus;
	/** Null when the content fills the height and scrolls by itself. */
	TSharedPtr<SScrollBox> Scroll;
};
