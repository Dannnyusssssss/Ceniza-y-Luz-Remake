#include "CenizaBag.h"

namespace Ceniza
{
	void ListBag(const FProgress& Progress, const FGameCatalog& Catalog, EBagTab Tab, TArray<FBagCell>& Out)
	{
		Out.Reset();
		const auto Add = [&Out](EBagKind Kind, FName Item, int32 Count, int32 Max) { Out.Add({Kind, Item, Count, Max}); };

		if (Tab == EBagTab::Gear)
		{
			const FItemDef* Temple = Catalog.FindItemOfType(EItemType::Temple);
			if (Temple && Progress.HasFlag(StoryFlags::BladeTaken))
			{
				Add(EBagKind::Blade, Temple->Id, TempleLevel(Progress, Catalog), Catalog.Economy.TempleDamageFactors.Num());
			}
			if (Progress.HasAbility(AbilityIds::Pulse))
			{
				Add(EBagKind::Pulse, NAME_None, 1, 1);
			}
			if (Progress.HasAbility(AbilityIds::Dash))
			{
				Add(EBagKind::Dash, NAME_None, 1, 1);
			}
			for (const FItemDef& Item : Catalog.Items)
			{
				if (Item.Type == EItemType::Special && Progress.Inventory.Count(Item.Id) > 0)
				{
					Out.Add({EBagKind::Talisman, Item.Id, 1, 1, Progress.IsTalismanEquipped(Item.Id)});
				}
			}
			return;
		}

		for (const FItemDef& Item : Catalog.Items)
		{
			const int32 Count = Progress.Inventory.Count(Item.Id);
			if (Tab == EBagTab::Things && Item.Type == EItemType::Potion && Count > 0)
			{
				Add(EBagKind::Potion, Item.Id, Count, Item.MaxCount);
			}
			else if (Tab == EBagTab::Things && Item.Type == EItemType::HeartFragment)
			{
				// Only the fragments that have not yet made a heart.
				const int32 PerHeart = FMath::Max(Catalog.Economy.FragmentsPerHeart, 1);
				if (Count % PerHeart > 0)
				{
					Add(EBagKind::Fragment, Item.Id, Count % PerHeart, PerHeart);
				}
			}
			else if (Tab == EBagTab::Keys && Item.Type == EItemType::Key && Count > 0)
			{
				Add(EBagKind::Key, Item.Id, Count, Item.MaxCount);
			}
		}
	}
} // namespace Ceniza
