#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

#include "../Kit/SCenizaPage.h"
#include "CenizaPanelViews.h"

class SBox;

/**
 * The inventory: tabs for the gear, the things and the keys, a grid on the left and what the focused cell is on the right.
 * There is always a row to close it, so the focus has somewhere to be in an empty tab.
 */
class SCenizaInventoryPage : public SCenizaPage
{
public:
	SLATE_BEGIN_ARGS(SCenizaInventoryPage) {}
	/** A cell was confirmed. */
	SLATE_EVENT(FCenizaPanelIndex, OnCell)
	/** The focus is on a cell (Items.Num() for the way out). */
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
	TArray<TWeakPtr<SCenizaFocusable>> Cells;
	TWeakPtr<SCenizaFocusable> Leave;
	int32 Columns = 1;
};
