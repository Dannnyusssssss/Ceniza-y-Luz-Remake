#pragma once

#include "CoreMinimal.h"

#include "../Kit/SCenizaPage.h"

class SCenizaList;

/** The rows of the pause menu, to put the focus back where it was. */
enum class ECenizaPauseItem : uint8
{
	Resume,
	Inventory,
	Controls,
	Settings,
	ToStart,
};

/** What the pause menu has to show. */
struct FCenizaPauseView
{
	FText Zone;
	/** The whole objective, not the short line of the HUD; empty where there is none. */
	FText Objective;
	/** Why the game paused on its own; empty if the player asked for it. */
	FText Reason;
	FText Character;
	int64 Sparks = 0;
	/** In a zone with a game: the balance shows. */
	bool bAdventure = false;
	/** There is a bag to open: not in the practice arena. */
	bool bInventory = false;
	ECenizaPauseItem Initial = ECenizaPauseItem::Resume;
};

/**
 * The pause over the frozen game: the same column and veil as the title, with where the player is, what there is to do and
 * five choices. Back resumes.
 */
class SCenizaPausePage : public SCenizaPage
{
public:
	DECLARE_DELEGATE_OneParam(FOnChosen, ECenizaPauseItem);

	SLATE_BEGIN_ARGS(SCenizaPausePage) {}
	SLATE_ARGUMENT(FCenizaPauseView, View)
	SLATE_EVENT(FOnChosen, OnChosen)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	/** The corner with the action bar goes away, so the bar of the screen on top does not land on it. */
	virtual void SetCovered(bool bCovered) override;

private:
	TSharedRef<SWidget> MakeColumn(const FCenizaPauseView& View);
	TSharedRef<SWidget> MakeFoot();
	/** The character and, in a game, the Sparks carried. */
	TSharedRef<SWidget> MakeStatus(const FCenizaPauseView& View) const;
	void AddChoice(const TSharedRef<SCenizaList>& List, ECenizaPauseItem Item, const TCHAR* Key, ECenizaPauseItem Focused);
	void ConfirmFocused();
	void Resume();

	FOnChosen OnChosen;
	TSharedPtr<SWidget> Foot;
};
