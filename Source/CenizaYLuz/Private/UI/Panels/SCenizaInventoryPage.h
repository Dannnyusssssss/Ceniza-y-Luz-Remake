#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

#include "../Kit/SCenizaPage.h"
#include "CenizaPanelViews.h"

class SBox;
class SCenizaList;

/**
 * The inventory: tabs for the gear, the things and the keys, a grid on the left and what the focused cell is on the right.
 * The gear tab has the slots of the talismans over its grid. There is always a row to close it, so the focus has somewhere
 * to be in an empty tab.
 */
class SCenizaInventoryPage : public SCenizaPage
{
public:
	SLATE_BEGIN_ARGS(SCenizaInventoryPage) {}
	/** A cell was confirmed. */
	SLATE_EVENT(FCenizaPanelIndex, OnCell)
	/** The focus is on a slot or a cell, counted as in FCenizaBagPageView::Focus. */
	SLATE_EVENT(FCenizaPanelIndex, OnFocusCell)
	SLATE_EVENT(FCenizaPanelIndex, OnTab)
	SLATE_EVENT(FSimpleDelegate, OnBack)
	/** A key of the game (the inventory one). True if it was used. */
	SLATE_EVENT(FCenizaPanelKey, OnKey)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	void Refresh(const FCenizaBagPageView& InView);

	virtual void Handle(Ceniza::EUiCommand Command) override;
	virtual bool HandleKey(const FKeyEvent& Event) override;

private:
	TSharedRef<SWidget> MakeHeader();
	TSharedRef<SWidget> MakeGrid();
	/** The row of slots at the head of the list, Inside wide, if the tab has any. */
	void AddSlots(const TSharedRef<SCenizaList>& List, float Inside);
	/** A slot or a cell takes its place in the page. */
	void Take(const TSharedRef<SCenizaFocusable>& Cell, int32 Index, Ceniza::EConfirmHint Hint);
	/** The slot or cell with this index; nullptr for the way out. */
	const FCenizaBagItemView* Find(int32 Index) const;
	int32 Num() const { return View.Slots.Num() + View.Items.Num(); }
	void FocusCell(int32 Index);
	void ShowDetail(int32 Index);
	void PressCell(int32 Index);
	void ConfirmFocused();
	void NextTab();

	FCenizaPanelIndex OnCell;
	FCenizaPanelIndex OnFocusCell;
	FCenizaPanelIndex OnTab;
	FSimpleDelegate OnLeave;
	FCenizaPanelKey OnKey;
	FCenizaBagPageView View;
	TSharedPtr<SBox> Detail;
	/** The slots and then the cells of the grid, in the order of their indexes. */
	TArray<TWeakPtr<SCenizaFocusable>> Cells;
	TWeakPtr<SCenizaFocusable> Leave;
	int32 Columns = 1;
};
