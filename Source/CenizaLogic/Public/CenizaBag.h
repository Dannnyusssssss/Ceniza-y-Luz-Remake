#pragma once

#include "CoreMinimal.h"

#include "CenizaProgress.h"

/* What the inventory shows: the cells of each of its tabs. Nothing is equipped or compared: there is no system for it. */
namespace Ceniza
{
	enum class EBagTab : uint8
	{
		/** The Blade of Light with its temple, the abilities and the Talisman. */
		Gear,
		/** Potions and heart fragments. */
		Things,
		/** Keys and seals. */
		Keys,
		Count
	};

	enum class EBagKind : uint8
	{
		Blade,
		Pulse,
		Dash,
		Talisman,
		Potion,
		Fragment,
		Key,
	};

	struct FBagCell
	{
		EBagKind Kind = EBagKind::Key;
		/** Its row of Items; none for the abilities. */
		FName Item;
		/** The temple of the Blade, or how many are carried. */
		int32 Count = 0;
		/** The most there can be (fragments: the ones that make a heart). */
		int32 Max = 0;
	};

	/** The cells of a tab, in a fixed order; only what the player has. */
	CENIZALOGIC_API void ListBag(const FProgress& Progress, const FGameCatalog& Catalog, EBagTab Tab, TArray<FBagCell>& Out);
} // namespace Ceniza
