#pragma once

#include "CoreMinimal.h"

#include "CenizaMenu.h"

#include "../Kit/SCenizaPage.h"

class SCenizaList;
class SCenizaRowButton;

/** The rows of the title menu, to put the focus back where it was. */
enum class ECenizaMenuItem : uint8
{
	/** Continue if there is a saved file, New game if not. */
	Default,
	Continue,
	NewGame,
	Arena,
	Settings,
	Credits,
	Quit,
};

/** What the title menu has to show. */
struct FCenizaMenuView
{
	Ceniza::ESaveState Save = Ceniza::ESaveState::None;
	/** The lines under Continue while it has the focus: the summary of the game, or why it is not available. */
	TArray<FText> Summary;
	/** Things to say once (settings damaged, data cleared...). */
	TArray<FText> Notices;
	FText Version;
	ECenizaMenuItem Initial = ECenizaMenuItem::Default;
};

/**
 * The title menu over the scene: the logotype and a column of choices on a veil at the left, the action bar and the version
 * at the bottom right. The column scrolls if it does not fit.
 */
class SCenizaMenuPage : public SCenizaPage
{
public:
	DECLARE_DELEGATE_OneParam(FOnChosen, ECenizaMenuItem);

	SLATE_BEGIN_ARGS(SCenizaMenuPage) {}
	SLATE_ARGUMENT(FCenizaMenuView, View)
	SLATE_EVENT(FOnChosen, OnChosen)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	/** The version goes away with the action bar, so the bar of the screen on top does not land on it. */
	virtual void SetCovered(bool bCovered) override;

#if !UE_BUILD_SHIPPING
	/** Development: the veils with nothing written on them, to measure what lies behind the words. */
	void DebugHideWords();
#endif

private:
	TSharedRef<SWidget> MakeColumn(const FCenizaMenuView& View);
	TSharedRef<SWidget> MakeFoot(const FCenizaMenuView& View);
	TSharedRef<SCenizaRowButton> AddChoice(
		const TSharedRef<SCenizaList>& List, ECenizaMenuItem Item, const TCHAR* Key, bool bUnavailable = false);
	/** Lines that stay under a row (the summary of the saved game, or why it is not available). */
	void AddSummary(const TSharedRef<SCenizaList>& List, const TArray<FText>& Lines);
	/**
	 * A line that shows while its row has the focus, in a place of its own under the list: the rows stay evenly spaced and
	 * nothing moves when it appears.
	 */
	TSharedRef<SWidget> MakeHint(const TSharedRef<SCenizaRowButton>& Row, const FText& Words) const;
	void ConfirmFocused();

	FOnChosen OnChosen;
	ECenizaMenuItem Initial = ECenizaMenuItem::Default;
	TSharedPtr<SWidget> Column;
	TSharedPtr<SWidget> Foot;
};
