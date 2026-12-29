#include "CenizaEconomy.h"

#include "Algo/StableSort.h"

namespace Ceniza
{
	FGrantResult GrantItem(FProgress& Progress, const FGameCatalog& Catalog, FName Item, int32 Amount)
	{
		FGrantResult Result;
		const FItemDef* Def = Catalog.FindItem(Item);
		if (!Def || Amount <= 0)
		{
			return Result;
		}
		Result.Status = EChestStatus::Opened;
		Result.Item = Item;
		Result.Type = Def->Type;
		Result.Amount = Amount;

		if (Def->Type == EItemType::Currency)
		{
			Result.Added = AddSparks(Progress, Catalog, Amount);
			return Result;
		}

		const int32 HeartsBefore = MaxHearts(Progress, Catalog);
		Result.Added = Progress.Inventory.Add(*Def, Amount);
		const int32 Left = Amount - Result.Added;
		if (Left > 0 && (Def->Type == EItemType::Potion || Def->Type == EItemType::Temple))
		{
			const int32 Each = Def->Type == EItemType::Potion ? SellPrice(Catalog, Item) : Catalog.Economy.TempleOverflowSparks;
			Result.SparksInstead = AddSparks(Progress, Catalog, Left * Each);
		}
		if (MaxHearts(Progress, Catalog) > HeartsBefore)
		{
			Result.bHeartGained = true;
			Progress.Quarters = MaxQuarters(Progress, Catalog);
		}
		return Result;
	}

	FGrantResult OpenChest(FProgress& Progress, const FGameCatalog& Catalog, FName Chest)
	{
		FGrantResult Result;
		const FChestDef* Def = Catalog.FindChest(Chest);
		if (!Def)
		{
			return Result;
		}
		if (Progress.IsChestOpen(Chest))
		{
			Result.Status = EChestStatus::AlreadyOpen;
			return Result;
		}
		Result = GrantItem(Progress, Catalog, Def->Item, Def->Amount);
		if (Result.Status == EChestStatus::Opened)
		{
			Progress.Chests.Add(Chest);
		}
		return Result;
	}

	FShopOffer OfferFor(const FProgress& Progress, const FGameCatalog& Catalog, FName Entry)
	{
		FShopOffer Offer;
		Offer.Entry = Entry;
		const FShopEntry* Row = Catalog.FindShopEntry(Entry);
		const FItemDef* Item = Row ? Catalog.FindItem(Row->Item) : nullptr;
		if (!Item)
		{
			return Offer;
		}
		Offer.Item = Item->Id;
		Offer.Price = Row->Price;

		const int32 Owned = Progress.Inventory.Count(Item->Id);
		const bool bStockGone = Row->Stock >= 0 && Progress.Purchases.FindRef(Entry) >= Row->Stock;
		Offer.bOwned = Item->MaxCount == 1 && Owned >= 1;
		if (bStockGone || Offer.bOwned)
		{
			Offer.Status = EShopStatus::SoldOut;
		}
		else if (Row->TempleLevel > 0 && Row->TempleLevel <= TempleLevel(Progress, Catalog))
		{
			Offer.Status = EShopStatus::SoldOut;
		}
		else if (Row->TempleLevel > 0 && Row->TempleLevel != TempleLevel(Progress, Catalog) + 1)
		{
			Offer.Status = EShopStatus::Locked;
		}
		else if (Owned >= Item->MaxCount)
		{
			Offer.Status = EShopStatus::Limit;
		}
		else if (GetSparks(Progress, Catalog) < Row->Price)
		{
			Offer.Status = EShopStatus::NotEnoughSparks;
		}
		else
		{
			Offer.Status = EShopStatus::Ok;
		}
		return Offer;
	}

	void ListOffers(const FProgress& Progress, const FGameCatalog& Catalog, FName Vendor, TArray<FShopOffer>& Out)
	{
		TArray<const FShopEntry*> Rows;
		for (const FShopEntry& Row : Catalog.Shop)
		{
			if (Row.Vendor == Vendor)
			{
				Rows.Add(&Row);
			}
		}
		Algo::StableSortBy(Rows, [](const FShopEntry* Row) { return Row->Order; });

		const int32 Level = TempleLevel(Progress, Catalog);
		Out.Reset(Rows.Num());
		for (const FShopEntry* Row : Rows)
		{
			if (Row->TempleLevel > 0 && Row->TempleLevel != Level + 1)
			{
				// Shown only as the sold out last level, once the Blade is past everything on sale.
				const bool bHigherExists = Rows.ContainsByPredicate(
					[Row](const FShopEntry* Other) { return Other->Item == Row->Item && Other->TempleLevel > Row->TempleLevel; });
				if (bHigherExists || Row->TempleLevel > Level)
				{
					continue;
				}
			}
			Out.Add(OfferFor(Progress, Catalog, Row->Id));
		}
	}

	EShopStatus Buy(FProgress& Progress, const FGameCatalog& Catalog, FName Entry)
	{
		const FShopOffer Offer = OfferFor(Progress, Catalog, Entry);
		if (Offer.Status != EShopStatus::Ok)
		{
			return Offer.Status;
		}
		const FShopEntry* Row = Catalog.FindShopEntry(Entry);
		const FItemDef* Item = Catalog.FindItem(Offer.Item);
		AddSparks(Progress, Catalog, -Offer.Price);
		Progress.Inventory.Add(*Item, 1);
		if (Row->Stock >= 0)
		{
			Progress.Purchases.FindOrAdd(Entry) += 1;
		}
		return EShopStatus::Ok;
	}

	int32 SellPrice(const FGameCatalog& Catalog, FName Item)
	{
		const FItemDef* Def = Catalog.FindItem(Item);
		if (!Def || !Def->bSellable)
		{
			return 0;
		}
		const FShopEntry* Row = Catalog.Shop.FindByPredicate([Item](const FShopEntry& Entry) { return Entry.Item == Item; });
		return Row ? FMath::FloorToInt32(Row->Price * Catalog.Economy.ShopSellFactor) : 0;
	}

	bool Sell(FProgress& Progress, const FGameCatalog& Catalog, FName Item)
	{
		const FItemDef* Def = Catalog.FindItem(Item);
		if (!Def || !Def->bSellable || !Progress.Inventory.Remove(Item))
		{
			return false;
		}
		AddSparks(Progress, Catalog, SellPrice(Catalog, Item));
		return true;
	}

	int32 CountBuyable(const FProgress& Progress, const FGameCatalog& Catalog, FName Entry)
	{
		const FItemDef* Item = Catalog.FindItem(OfferFor(Progress, Catalog, Entry).Item);
		if (!Item)
		{
			return 0;
		}
		FProgress Trial = Progress;
		return BuyUpTo(Trial, Catalog, Entry, Item->MaxCount);
	}

	int32 BuyUpTo(FProgress& Progress, const FGameCatalog& Catalog, FName Entry, int32 Quantity)
	{
		int32 Bought = 0;
		while (Bought < Quantity && Buy(Progress, Catalog, Entry) == EShopStatus::Ok)
		{
			++Bought;
		}
		return Bought;
	}

	int32 SellUpTo(FProgress& Progress, const FGameCatalog& Catalog, FName Item, int32 Quantity)
	{
		int32 Sold = 0;
		while (Sold < Quantity && Sell(Progress, Catalog, Item))
		{
			++Sold;
		}
		return Sold;
	}

	bool UsePotion(FProgress& Progress, const FGameCatalog& Catalog, FPlayerHealth& Health, int64 Step, TArray<FLogicEvent>& Events)
	{
		const FItemDef* Potion = Catalog.FindItemOfType(EItemType::Potion);
		if (!Potion || Progress.Inventory.Count(Potion->Id) <= 0 || Health.Heal(Catalog.Economy.PotionHealQuarters, Step, Events) <= 0)
		{
			return false;
		}
		Progress.Inventory.Remove(Potion->Id);
		// Time only runs in the steps of the game: with the bag open, the protection starts on getting back.
		Health.Guard(PotionGuardTimeFor(Progress, Catalog));
		SyncHealth(Progress, Health);
		return true;
	}
} // namespace Ceniza
