#pragma once

#include "CoreMinimal.h"

#include "CenizaLogicEvent.h"
#include "CenizaProgress.h"

namespace Ceniza
{
	enum class EChestStatus : uint8
	{
		Opened,
		AlreadyOpen,
		/** Not in the data (or its item is not). */
		Unknown,
	};

	/** What came out of a chest, for the message. */
	struct FGrantResult
	{
		EChestStatus Status = EChestStatus::Unknown;
		FName Item;
		EItemType Type = EItemType::Currency;
		/** What the chest holds and what really went in. */
		int32 Amount = 0;
		int32 Added = 0;
		/** Sparks paid for what did not fit (potions, temple). */
		int32 SparksInstead = 0;
		/** The fragment completed a heart: Progress.Quarters is now full, call RestoreHealth. */
		bool bHeartGained = false;
	};

	/** Gives an item: what does not fit is paid in sparks (potions at their selling price, temple at its own). */
	CENIZALOGIC_API FGrantResult GrantItem(FProgress& Progress, const FGameCatalog& Catalog, FName Item, int32 Amount);

	/** Opens a chest once. */
	CENIZALOGIC_API FGrantResult OpenChest(FProgress& Progress, const FGameCatalog& Catalog, FName Chest);

	enum class EShopStatus : uint8
	{
		/** It can be bought (or it was). */
		Ok,
		SoldOut,
		/** A temple level that is not the next one. */
		Locked,
		/** No room for more. */
		Limit,
		NotEnoughSparks,
		Unknown,
	};

	struct FShopOffer
	{
		FName Entry;
		FName Item;
		int32 Price = 0;
		EShopStatus Status = EShopStatus::Unknown;
		/** The player already has the only one there can be. */
		bool bOwned = false;
	};

	/** State of one row of the shop now. */
	CENIZALOGIC_API FShopOffer OfferFor(const FProgress& Progress, const FGameCatalog& Catalog, FName Entry);

	/** What a merchant shows, in order. Of the temple rows only the next level (or the last one, sold out). */
	CENIZALOGIC_API void ListOffers(const FProgress& Progress, const FGameCatalog& Catalog, FName Vendor, TArray<FShopOffer>& Out);

	/** Buys a row. If the result is not Ok nothing changes. */
	CENIZALOGIC_API EShopStatus Buy(FProgress& Progress, const FGameCatalog& Catalog, FName Entry);

	/** What the merchant pays for one; 0 if he does not buy it. */
	CENIZALOGIC_API int32 SellPrice(const FGameCatalog& Catalog, FName Item);

	/** Sells one. False if it cannot be sold or there is none. */
	CENIZALOGIC_API bool Sell(FProgress& Progress, const FGameCatalog& Catalog, FName Item);

	/** How many of a row can be bought now, one after another, by the rules of Buy. */
	CENIZALOGIC_API int32 CountBuyable(const FProgress& Progress, const FGameCatalog& Catalog, FName Entry);

	/** Buys up to Quantity of a row. Returns how many were bought. */
	CENIZALOGIC_API int32 BuyUpTo(FProgress& Progress, const FGameCatalog& Catalog, FName Entry, int32 Quantity);

	/** Sells up to Quantity of an item. Returns how many were sold. */
	CENIZALOGIC_API int32 SellUpTo(FProgress& Progress, const FGameCatalog& Catalog, FName Item, int32 Quantity);

	/**
	 * Drinks a potion: heals and uses one. Not used if there is none, the life is full or the player fell.
	 * Reports PlayerHealed; with the Firm Stone worn, the drinker is protected for a moment.
	 */
	CENIZALOGIC_API bool UsePotion(
		FProgress& Progress, const FGameCatalog& Catalog, FPlayerHealth& Health, int64 Step, TArray<FLogicEvent>& Events);
} // namespace Ceniza
