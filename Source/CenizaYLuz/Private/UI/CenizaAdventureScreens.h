#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

class SCenizaScreen;
struct FCenizaUiContext;

/** One offer of a shop as it is shown. */
struct FCenizaShopLine
{
	FText Name;
	FText Description;
	FText Price;
	/** Why it cannot be bought now; empty if it can. */
	FText Reason;
};

struct FCenizaShopView
{
	FText Sparks;
	TArray<FCenizaShopLine> Lines;
	/** Label of the button that sells a potion, or the note that there is none. */
	FText Sell;
	/** What the last action did. */
	FText Feedback;
	/** Which button gets the focus: a line, then selling, then leaving. */
	int32 Focus = 0;
};

struct FCenizaInventoryView
{
	TArray<FText> Lines;
	FText Feedback;
};

/**
 * The screens of the adventure: a conversation, a sign, the shop and the inventory. The game waits while they are up
 * (nothing advances by itself) and they work with keyboard, mouse and gamepad.
 */
namespace CenizaAdventureScreens
{
	/** A box at the foot of the window with the speaker, the line and one button (next or close). */
	TSharedRef<SCenizaScreen> MakeDialogue(const FCenizaUiContext& Context, const FText& Speaker, const FText& Line, const FText& Button,
		const FText& Hint, TFunction<void()> OnNext, TFunction<void()> OnClose, TFunction<bool(const FKey&)> OnKey);

	TSharedRef<SCenizaScreen> MakeSign(
		const FCenizaUiContext& Context, const FText& Text, TFunction<void()> OnClose, TFunction<bool(const FKey&)> OnKey);

	TSharedRef<SCenizaScreen> MakeShop(const FCenizaUiContext& Context, const FCenizaShopView& View, TFunction<void(int32)> OnBuy,
		TFunction<void()> OnSell, TFunction<void()> OnClose);

	TSharedRef<SCenizaScreen> MakeInventory(const FCenizaUiContext& Context, const FCenizaInventoryView& View, TFunction<void()> OnDrink,
		TFunction<void()> OnClose, TFunction<bool(const FKey&)> OnKey);
} // namespace CenizaAdventureScreens
