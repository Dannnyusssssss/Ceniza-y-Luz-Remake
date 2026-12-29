#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "CenizaItems.h"
#include "CenizaPanelRules.h"

#include "../Kit/CenizaKit.h"
#include "../Kit/CenizaUiArt.h"

class SCenizaActionBar;
class STextBlock;

/* The pieces shared by the panels of the adventure. */
namespace CenizaPanelParts
{
	/** Widths of the shop and the inventory: the list on the left, the detail on the right. */
	inline constexpr float ListWidth = 860.0f;
	inline constexpr float DetailWidth = 720.0f;
	/** Drawings of items, in design pixels. */
	inline constexpr float RowArt = 64.0f;
	inline constexpr float CellArt = 96.0f;
	inline constexpr float DetailArt = 128.0f;
	/** Widest the action bar of a panel gets before wrapping. */
	inline constexpr float BarWidth = 1200.0f;
	/** Ring of a coloured drawing on a row, so it reads on the light plate of the focus too. */
	inline constexpr float RowRing = 2.0f;
	/** How dark the scene behind a panel is. */
	inline constexpr float SceneDim = 0.45f;

	/** A text on one line: it never wraps. */
	TSharedRef<STextBlock> Line(const FCenizaKit& Kit, CenizaUi::ETextStyle Style, const FText& Content, const FLinearColor& Color);

	/** The confirm key with what it does. */
	TSharedRef<SWidget> ConfirmHint(const FCenizaKit& Kit, const FText& Label);

	/** What the action bar says Confirm does on the focused row or cell (empty: nothing). */
	FText HintText(const FCenizaKit& Kit, Ceniza::EConfirmHint Hint);

	/** A warning sign and words: a state that is never told by colour alone. */
	TSharedRef<SWidget> Warning(const FCenizaKit& Kit, CenizaUi::ETextStyle Style, const FText& Content, const FLinearColor& Color);

	/** The drawing of a talisman, told apart by its identifier. */
	CenizaUiArt::EArt TalismanArt(FName Item);

	/** The drawing of an item; TempleLevel picks the Blade's temple. */
	CenizaUiArt::EArt ItemArt(Ceniza::EItemType Type, FName Item, int32 TempleLevel);

	/** The screen of a shop or inventory: the dimmed scene, a header, the list and detail, and the action bar. */
	TSharedRef<SWidget> Frame(const TSharedRef<SWidget>& Header, const TSharedRef<SWidget>& List, const TSharedRef<SWidget>& Detail,
		const TSharedRef<SWidget>& ActionBar);
} // namespace CenizaPanelParts

/** The names of the tabs of a panel, the open one marked by a line under it. Clicking one opens it; it takes no focus. */
class SCenizaTabStrip : public SCompoundWidget
{
public:
	DECLARE_DELEGATE_OneParam(FOnTab, int32);

	SLATE_BEGIN_ARGS(SCenizaTabStrip) : _Index(0), _Wrap(false) {}
	SLATE_ARGUMENT(TArray<FText>, Tabs)
	SLATE_ARGUMENT(int32, Index)
	/** Names that do not fit go to a second line; it needs to be given its width. */
	SLATE_ARGUMENT(bool, Wrap)
	SLATE_EVENT(FOnTab, OnChosen)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);
};

/** The balance of Sparks: the coin and the number, which counts to its new value after a deal. */
class SCenizaBalance : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaBalance) : _From(0), _Value(0) {}
	SLATE_ARGUMENT(int64, From)
	SLATE_ARGUMENT(int64, Value)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

private:
	FText GetNumber() const;
	EActiveTimerReturnType Count(double CurrentTime, float DeltaTime);

	FCenizaKit Kit;
	int64 From = 0;
	int64 Value = 0;
	double StartedAt = -1.0;
	int64 Shown = 0;
};
