#include "CenizaProgress.h"

namespace Ceniza
{
	bool FProgress::operator==(const FProgress& Other) const
	{
		return Character == Other.Character && Place == Other.Place && Beacon == Other.Beacon && Quarters == Other.Quarters &&
			   Inventory == Other.Inventory && Chests == Other.Chests && Puzzles == Other.Puzzles && Gates == Other.Gates &&
			   Flags == Other.Flags && Abilities == Other.Abilities && Bosses == Other.Bosses && Talismans == Other.Talismans &&
			   Purchases.OrderIndependentCompareEqual(Other.Purchases);
	}

	FProgress NewProgress(const FGameCatalog& Catalog, FName Character)
	{
		FProgress Progress;
		Progress.Character = Character;
		Progress.Place = {Catalog.StartZone, Catalog.StartEntry};
		if (const FItemDef* Temple = Catalog.FindItemOfType(EItemType::Temple))
		{
			Progress.Inventory.Set(*Temple, MinItemCount(EItemType::Temple));
		}
		Progress.Quarters = MaxQuarters(Progress, Catalog);
		return Progress;
	}

	int32 GetSparks(const FProgress& Progress, const FGameCatalog& Catalog)
	{
		const FItemDef* Sparks = Catalog.FindItemOfType(EItemType::Currency);
		return Sparks ? Progress.Inventory.Count(Sparks->Id) : 0;
	}

	int32 AddSparks(FProgress& Progress, const FGameCatalog& Catalog, int32 Amount)
	{
		const FItemDef* Sparks = Catalog.FindItemOfType(EItemType::Currency);
		if (!Sparks)
		{
			return 0;
		}
		const int32 Before = Progress.Inventory.Count(Sparks->Id);
		const int64 Wanted = static_cast<int64>(Before) + Amount;
		Progress.Inventory.Set(*Sparks, static_cast<int32>(FMath::Clamp<int64>(Wanted, 0, Sparks->MaxCount)));
		return Progress.Inventory.Count(Sparks->Id) - Before;
	}

	int32 TempleLevel(const FProgress& Progress, const FGameCatalog& Catalog)
	{
		const FItemDef* Temple = Catalog.FindItemOfType(EItemType::Temple);
		const int32 Count = Temple ? Progress.Inventory.Count(Temple->Id) : 0;
		return FMath::Max(Count, MinItemCount(EItemType::Temple));
	}

	double TempleDamageFactor(const FProgress& Progress, const FGameCatalog& Catalog)
	{
		const TArray<double>& Factors = Catalog.Economy.TempleDamageFactors;
		if (Factors.IsEmpty())
		{
			return 1.0;
		}
		return Factors[FMath::Clamp(TempleLevel(Progress, Catalog) - 1, 0, Factors.Num() - 1)];
	}

	int32 MaxHearts(const FProgress& Progress, const FGameCatalog& Catalog)
	{
		const FItemDef* Fragment = Catalog.FindItemOfType(EItemType::HeartFragment);
		const int32 Fragments = Fragment ? Progress.Inventory.Count(Fragment->Id) : 0;
		const int32 Gained = Fragments / FMath::Max(Catalog.Economy.FragmentsPerHeart, 1);
		return FMath::Min(Catalog.Health.StartHearts + Gained, Catalog.Health.MaxHearts);
	}

	int32 MaxQuarters(const FProgress& Progress, const FGameCatalog& Catalog)
	{
		return FMath::Max(MaxHearts(Progress, Catalog), 1) * FMath::Max(Catalog.Health.QuartersPerHeart, 1);
	}

	double DodgeCooldownFactor(const FProgress& Progress, const FGameCatalog& Catalog)
	{
		return Progress.IsTalismanEquipped(ItemIds::Talisman) ? Catalog.Talismans.DodgeCooldownFactor : 1.0;
	}

	void RestoreHealth(const FProgress& Progress, const FGameCatalog& Catalog, FPlayerHealth& Health)
	{
		Health.Restore(Catalog.Health, MaxHearts(Progress, Catalog), Progress.Quarters);
	}

	void SyncHealth(FProgress& Progress, const FPlayerHealth& Health)
	{
		Progress.Quarters = FMath::Max(Health.GetQuarters(), 1);
	}
} // namespace Ceniza
