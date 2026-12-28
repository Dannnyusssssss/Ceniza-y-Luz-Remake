#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "CenizaKit.h"

class SCenizaFocusable;
class SCenizaList;
struct FCenizaBarAction;

/**
 * A screen built with the pieces of the kit. It owns the order of its items, by columns, and there is always exactly one
 * with the focus: up and down go round the column, left and right go to the next column without going round, and if the
 * focused item goes away the closest one takes over. A screen on top of another (a question) holds the focus until it
 * closes.
 */
class SCenizaPage : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaPage) {}
	SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	/** Adds an item after the others of its column. */
	void AddItem(const TSharedRef<SCenizaFocusable>& Item, int32 Column = 0);

	/** The list that page up, page down and the right stick scroll while a column has the focus. */
	void SetColumnList(int32 Column, const TSharedRef<SCenizaList>& List);

	/** The item focused when the screen opens (the first one if none is set). */
	void SetInitialItem(const TSharedRef<SCenizaFocusable>& Item);

	void FocusInitial();

	/** Gives the focus back to an item if nothing of this screen holds it. */
	void EnsureFocus();

	/** A menu command from the keyboard or the gamepad. */
	virtual void Handle(Ceniza::EUiCommand Command);

	/** A key before it is read as a command (a screen with keys of the game). True: used, and nothing else gets it. */
	virtual bool HandleKey(const FKeyEvent& Event) { return false; }

	/** A mouse button before any widget sees the click (a screen waiting for one). True: used. */
	virtual bool HandleMouseButton(const FKey& Button) { return false; }

	/** The key or button of a command was let go (for a screen that does something while it is held). */
	virtual void HandleRelease(Ceniza::EUiCommand Command) {}

	/** The right stick pushed sideways (-1 to 1; 0 when it comes back), for a screen that turns something with it. */
	virtual void HandleLook(float Value) {}

	/** True for a screen that any key or button answers, not only the menu's own. */
	virtual bool TakesAnyKey() const { return false; }

	/** The confirm key or button was let go. */
	void ReleaseConfirm();

	/** Another screen is on top, or no longer: a covered screen hides its action bar, which would lie under the other one. */
	virtual void SetCovered(bool bCovered);

	void PlayOpen();
	void PlayClose(FSimpleDelegate OnDone);

	const FCenizaKit& GetKit() const { return Kit; }

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FCursorReply OnCursorQuery(const FGeometry& MyGeometry, const FPointerEvent& CursorEvent) const override;

protected:
	void SetPageContent(const TSharedRef<SWidget>& Content);

	/** Forgets the items and lists, before building the content again. */
	void ResetItems();

	/** The action bar of this screen (LineWidth: see SCenizaActionBar). Its Confirm hint follows the focused item. */
	TSharedRef<SWidget> MakeActionBar(TArray<FCenizaBarAction> Actions, float LineWidth = 0.0f);

	/** How this screen comes and goes. */
	virtual CenizaUi::FMotion GetPageMotion() const { return Kit.Motion(); }

	/** The place of the focused item among those added (the last one focused if the screen does not hold the focus). */
	int32 GetFocusedIndex() const;
	/** Focuses the item added in that place, or the closest usable one. */
	void FocusIndex(int32 Index);

	FCenizaKit Kit;

private:
	struct FEntry
	{
		TWeakPtr<SCenizaFocusable> Item;
		int32 Column = 0;
	};

	bool IsUsable(int32 Index) const;
	/** What Confirm does where the focus is: the item's words, or else the screen's. */
	FText GetConfirmLabel(FText ScreenLabel) const;
	int32 FindFocused() const;
	void FocusEntry(int32 Index);
	void MoveInColumn(int32 Current, int32 Step);
	void MoveToColumn(int32 Current, int32 Step);
	float GetOpenShare() const;
	FLinearColor GetFadeTint() const;
	TOptional<FSlateRenderTransform> GetSlide() const;
	EActiveTimerReturnType WaitForClose(double CurrentTime, float DeltaTime);

	TArray<FEntry> Entries;
	TMap<int32, TWeakPtr<SCenizaList>> Lists;
	TWeakPtr<SCenizaFocusable> Initial;
	TWeakPtr<SCenizaFocusable> HeldItem;
	TWeakPtr<SWidget> ActionBar;
	FSimpleDelegate OnBack;
	FSimpleDelegate OnClosed;
	double OpenedAt = -1.0;
	double ClosingAt = -1.0;
	int32 LastIndex = 0;
};
