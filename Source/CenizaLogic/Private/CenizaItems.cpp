#include "CenizaItems.h"

namespace Ceniza
{
	namespace ItemIds
	{
		const FName Talisman(TEXT("Talisman"));
		const FName SparkAmulet(TEXT("SparkAmulet"));
		const FName FirmStone(TEXT("FirmStone"));
		const FName SeekerPendant(TEXT("SeekerPendant"));
		const FName EchoSeal(TEXT("EchoSeal"));
		const FName BreakShard(TEXT("BreakShard"));
	} // namespace ItemIds

	bool ParseItemType(const FString& Text, EItemType& Out)
	{
		struct FItemTypeName
		{
			const TCHAR* Name;
			EItemType Type;
		};
		const FItemTypeName Names[] = {
			{TEXT("Currency"), EItemType::Currency},
			{TEXT("Potion"), EItemType::Potion},
			{TEXT("Temple"), EItemType::Temple},
			{TEXT("HeartFragment"), EItemType::HeartFragment},
			{TEXT("Key"), EItemType::Key},
			{TEXT("Special"), EItemType::Special},
		};
		for (const FItemTypeName& Candidate : Names)
		{
			if (Text.Equals(Candidate.Name, ESearchCase::CaseSensitive))
			{
				Out = Candidate.Type;
				return true;
			}
		}
		return false;
	}

	int32 FInventory::Add(const FItemDef& Item, int32 Amount)
	{
		if (Amount <= 0)
		{
			return 0;
		}
		const int32 Current = Count(Item.Id);
		const int32 Added = FMath::Min(Amount, FMath::Max(Item.MaxCount - Current, 0));
		if (Added > 0)
		{
			Counts.Add(Item.Id, Current + Added);
		}
		return Added;
	}

	bool FInventory::Remove(FName Item, int32 Amount)
	{
		const int32 Current = Count(Item);
		if (Amount <= 0 || Current < Amount)
		{
			return false;
		}
		if (Current == Amount)
		{
			Counts.Remove(Item);
		}
		else
		{
			Counts.Add(Item, Current - Amount);
		}
		return true;
	}

	void FInventory::Set(const FItemDef& Item, int32 NewCount)
	{
		const int32 Clamped = FMath::Clamp(NewCount, MinItemCount(Item.Type), FMath::Max(Item.MaxCount, MinItemCount(Item.Type)));
		if (Clamped == 0)
		{
			Counts.Remove(Item.Id);
		}
		else
		{
			Counts.Add(Item.Id, Clamped);
		}
	}
} // namespace Ceniza
