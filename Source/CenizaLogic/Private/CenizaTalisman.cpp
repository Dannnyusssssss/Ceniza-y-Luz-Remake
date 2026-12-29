#include "CenizaTalisman.h"

#include "CenizaCatalog.h"
#include "CenizaPlayerMotion.h"
#include "CenizaProgress.h"

namespace Ceniza
{
	namespace
	{
		/** Tolerance when flooring sums of fractions. */
		constexpr double SparkEpsilon = 1e-9;

		/** Ok if Item is a talisman of the data, owned and not worn. */
		ETalismanResult CanPutOn(const FProgress& Progress, const FGameCatalog& Catalog, FName Item)
		{
			if (!IsTalisman(Catalog, Item))
			{
				return ETalismanResult::Unknown;
			}
			if (Progress.Inventory.Count(Item) <= 0)
			{
				return ETalismanResult::NotOwned;
			}
			return Progress.IsTalismanEquipped(Item) ? ETalismanResult::AlreadyEquipped : ETalismanResult::Ok;
		}
	} // namespace

	bool IsAttackPlaying(const FPlayerMotion& Motion, double PulseAge, double PulseGesture)
	{
		return Motion.GetCombo().IsAttacking() || (PulseAge >= 0.0 && PulseAge < PulseGesture);
	}

	bool IsTalisman(const FGameCatalog& Catalog, FName Item)
	{
		const FItemDef* Def = Catalog.FindItem(Item);
		return Def && Def->Type == EItemType::Special;
	}

	void ListOwnedTalismans(const FProgress& Progress, const FGameCatalog& Catalog, TArray<FName>& Out)
	{
		Out.Reset();
		for (const FItemDef& Item : Catalog.Items)
		{
			if (Item.Type == EItemType::Special && Progress.Inventory.Count(Item.Id) > 0)
			{
				Out.Add(Item.Id);
			}
		}
	}

	ETalismanResult EquipTalisman(FProgress& Progress, const FGameCatalog& Catalog, FName Item, bool bMidAttack)
	{
		if (bMidAttack)
		{
			return ETalismanResult::MidAttack;
		}
		const ETalismanResult Result = CanPutOn(Progress, Catalog, Item);
		if (Result != ETalismanResult::Ok)
		{
			return Result;
		}
		if (Progress.Talismans.Num() >= Catalog.Talismans.Slots)
		{
			return ETalismanResult::SlotsFull;
		}
		Progress.Talismans.Add(Item);
		return ETalismanResult::Ok;
	}

	ETalismanResult UnequipTalisman(FProgress& Progress, FName Item, bool bMidAttack)
	{
		if (bMidAttack)
		{
			return ETalismanResult::MidAttack;
		}
		return Progress.Talismans.Remove(Item) > 0 ? ETalismanResult::Ok : ETalismanResult::NotEquipped;
	}

	ETalismanResult ReplaceTalisman(FProgress& Progress, const FGameCatalog& Catalog, FName Worn, FName Item, bool bMidAttack)
	{
		if (bMidAttack)
		{
			return ETalismanResult::MidAttack;
		}
		const int32 Slot = Progress.Talismans.Find(Worn);
		if (Slot == INDEX_NONE)
		{
			return ETalismanResult::NotEquipped;
		}
		const ETalismanResult Result = CanPutOn(Progress, Catalog, Item);
		if (Result == ETalismanResult::Ok)
		{
			Progress.Talismans[Slot] = Item;
		}
		return Result;
	}

	FCombatKitParams CombatKitFor(const FProgress& Progress, const FGameCatalog& Catalog)
	{
		FCombatKitParams Kit = Catalog.Kit;
		const FTalismanRules& Rules = Catalog.Talismans;
		if (Progress.IsTalismanEquipped(ItemIds::SparkAmulet))
		{
			Kit.Charges.Max += Rules.ChargeBonus;
			Kit.Charges.HitsPerCharge = Rules.ChargeHitsPerCharge;
		}
		if (Progress.IsTalismanEquipped(ItemIds::EchoSeal))
		{
			Kit.Counter.DamageFactor = Rules.CounterDamageFactor;
		}
		return Kit;
	}

	double PotionGuardTimeFor(const FProgress& Progress, const FGameCatalog& Catalog)
	{
		return Progress.IsTalismanEquipped(ItemIds::FirmStone) ? Catalog.Talismans.PotionGuardTime : 0.0;
	}

	FGuardianBreakBonus BreakBonusFor(const FProgress& Progress, const FGameCatalog& Catalog)
	{
		FGuardianBreakBonus Bonus;
		if (Progress.IsTalismanEquipped(ItemIds::BreakShard))
		{
			Bonus.ArmorDown = Catalog.Talismans.BreakArmorDownBonus;
			Bonus.Stagger = Catalog.Talismans.BreakStaggerBonus;
		}
		return Bonus;
	}

	int32 ScaleSparkDrop(const FProgress& Progress, const FGameCatalog& Catalog, int32 Count, double& Carry)
	{
		if (Count <= 0 || !Progress.IsTalismanEquipped(ItemIds::SeekerPendant))
		{
			return Count;
		}
		const double Total = Count * FMath::Max(Catalog.Talismans.SparkFactor, 1.0) + Carry;
		const int32 Whole = FMath::FloorToInt32(Total + SparkEpsilon);
		Carry = FMath::Max(Total - Whole, 0.0);
		return Whole;
	}
} // namespace Ceniza
