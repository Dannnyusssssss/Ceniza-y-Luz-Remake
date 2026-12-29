#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** What an item is. Sparks are the money; Temple counts the level of the Blade. */
	enum class EItemType : uint8
	{
		Currency,
		Potion,
		Temple,
		HeartFragment,
		Key,
		Special,
	};

	/** One row of Data/Items.csv. */
	struct FItemDef
	{
		FName Id;
		EItemType Type = EItemType::Currency;
		int32 MaxCount = 0;
		bool bSellable = false;
		/** String Table keys. */
		FName NameKey;
		FName DescriptionKey;
	};

	/** Item ids the rules need by name. */
	namespace ItemIds
	{
		/** The talismans (items of type Special); CenizaTalisman.h says what each one does. */
		/** The Talisman of Embers: shorter wait between rolls. */
		CENIZALOGIC_API extern const FName Talisman;
		CENIZALOGIC_API extern const FName SparkAmulet;
		CENIZALOGIC_API extern const FName FirmStone;
		CENIZALOGIC_API extern const FName SeekerPendant;
		CENIZALOGIC_API extern const FName EchoSeal;
		CENIZALOGIC_API extern const FName BreakShard;
	} // namespace ItemIds

	/** The fewest of an item the player can have: the Blade is always at least at temple 1. */
	inline int32 MinItemCount(EItemType Type)
	{
		return Type == EItemType::Temple ? 1 : 0;
	}

	/** "Currency", "Potion"... to the type. False if the text is none of them. */
	CENIZALOGIC_API bool ParseItemType(const FString& Text, EItemType& Out);

	/** What the player carries: a count per item, always within [minimum, MaxCount] of its definition. */
	class CENIZALOGIC_API FInventory
	{
	public:
		int32 Count(FName Item) const { return Counts.FindRef(Item); }

		/** Adds up to Amount without going over MaxCount. Returns what was really added. */
		int32 Add(const FItemDef& Item, int32 Amount);

		/** Takes Amount away. False (and nothing changes) if there is not that much. */
		bool Remove(FName Item, int32 Amount = 1);

		/** Sets the count, clamped to the limits of the item. */
		void Set(const FItemDef& Item, int32 NewCount);

		/** Items with a count above zero. */
		const TMap<FName, int32>& GetCounts() const { return Counts; }

		bool operator==(const FInventory& Other) const { return Counts.OrderIndependentCompareEqual(Other.Counts); }

		bool operator!=(const FInventory& Other) const { return !(*this == Other); }

	private:
		TMap<FName, int32> Counts;
	};
} // namespace Ceniza
