#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

#include "CenizaPanelRules.h"

#include "../Kit/SCenizaPage.h"
#include "CenizaPanelViews.h"

class SBox;

/**
 * The shop: tabs to buy or sell, the rows on the left, what the focused one does, how many are carried and what would be left
 * on the right, and the balance always in sight. It only shows: what a row does is the host's.
 */
class SCenizaShopPage : public SCenizaPage
{
public:
	SLATE_BEGIN_ARGS(SCenizaShopPage) {}
	/** A row was confirmed. */
	SLATE_EVENT(FCenizaPanelIndex, OnRow)
	/** The focus is on a row (Rows.Num() for the way out). */
	SLATE_EVENT(FCenizaPanelIndex, OnFocusRow)
	SLATE_EVENT(FCenizaPanelIndex, OnTab)
	SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	void Refresh(const FCenizaShopPageView& InView);

	virtual void Handle(Ceniza::EUiCommand Command) override;

private:
	TSharedRef<SWidget> MakeHeader();
	TSharedRef<SWidget> MakeList();
	TSharedRef<SCenizaFocusable> MakeRow(int32 Index);
	/** What Confirm does on that row. */
	Ceniza::EConfirmHint GetHint(int32 Index) const;
	void FocusRow(int32 Index);
	void ShowDetail(int32 Index);
	void PressRow(int32 Index);
	void ConfirmFocused();
	void NextTab();

	FCenizaPanelIndex OnRow;
	FCenizaPanelIndex OnFocusRow;
	FCenizaPanelIndex OnTab;
	FSimpleDelegate OnLeave;
	FCenizaShopPageView View;
	TSharedPtr<SBox> Detail;
};
