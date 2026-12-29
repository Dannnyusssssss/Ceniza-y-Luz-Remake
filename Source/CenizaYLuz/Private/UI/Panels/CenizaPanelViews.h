#pragma once

#include "CoreMinimal.h"

#include "CenizaPanelRules.h"

#include "../Kit/CenizaUiArt.h"

/*
 * What the panels of the adventure show. The host fills them from the game's state; the pages only draw them and say what the
 * player did.
 */

/** A row, cell or tab the player pointed at or confirmed. */
DECLARE_DELEGATE_OneParam(FCenizaPanelIndex, int32);
/** A key of the game pressed over a panel. True if it was used. */
DECLARE_DELEGATE_RetVal_OneParam(bool, FCenizaPanelKey, const FKey&);

/** One page of a conversation or a sign. */
struct FCenizaDialogueView
{
	/** Who speaks, or the heading of a sign. */
	FText Speaker;
	FLinearColor SpeakerColor = FLinearColor::White;
	/** Already broken into lines, so nothing moves while they appear. */
	TArray<FString> Lines;
	/** What Confirm does: go on or close. */
	FText Hint;
};

/** One row of the shop, with what its detail says. */
struct FCenizaShopRowView
{
	CenizaUiArt::EArt Art = CenizaUiArt::EArt::Sparks;
	FText Name;
	FText Description;
	/** At the right end: the price, or why there is none. */
	FText Tag;
	/** Why it cannot be had (only when unavailable). */
	FText Reason;
	/** The detail: how many are carried and what would be left (or what is missing). */
	FText Have;
	FText After;
	bool bUnavailable = false;
	bool bShortOfSparks = false;
};

struct FCenizaShopPageView
{
	int32 Tab = 0;
	/** The focused row; Rows.Num() for the way out. */
	int32 Focus = 0;
	/** The balance before the last deal and now (the number counts from one to the other). */
	int64 SparksBefore = 0;
	int64 Sparks = 0;
	FText Feedback;
	/** Said instead of the rows when there are none. */
	FText Empty;
	/** Under the list. */
	FText Note;
	TArray<FCenizaShopRowView> Rows;
};

/** One cell of the inventory, with what its detail says. */
struct FCenizaBagItemView
{
	CenizaUiArt::EArt Art = CenizaUiArt::EArt::Spark;
	/** Under the drawing: a count or the temple level. */
	FText Caption;
	FText Name;
	FText Description;
	FText Extra;
	/** Confirm drinks it. */
	bool bCanDrink = false;
	/** What Confirm does with a talisman. */
	Ceniza::EGearAction Action = Ceniza::EGearAction::None;
	/** A talisman that is worn: its cell carries a mark and the word. */
	bool bEquipped = false;
};

/** One slot of the talismans. */
struct FCenizaBagSlotView
{
	/** What it holds; with bEmpty only its name and words are used. */
	FCenizaBagItemView Item;
	/** "Slot 1". */
	FText Heading;
	/** Under the heading: the talisman's name, or that it is empty. */
	FText Holds;
	bool bEmpty = true;
};

struct FCenizaBagPageView
{
	int32 Tab = 0;
	/** The focused slot or cell, counted over the slots and then the grid; past them, the way out. */
	int32 Focus = 0;
	int64 Sparks = 0;
	FText Hearts;
	FText Feedback;
	FText Empty;
	/** Over the slots (the gear tab only): how many are taken. */
	FText SlotsHeading;
	TArray<FCenizaBagSlotView> Slots;
	TArray<FCenizaBagItemView> Items;
};
