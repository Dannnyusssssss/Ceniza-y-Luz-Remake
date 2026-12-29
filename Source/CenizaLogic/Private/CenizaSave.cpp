#include "CenizaSave.h"

#include "CenizaSaveKeys.h"

namespace Ceniza
{
	namespace
	{
		void AppendLine(FString& Text, const TCHAR* Key, const FString& Value)
		{
			Text += Key;
			Text += TEXT("=");
			Text += Value;
			Text += TEXT("\n");
		}

		void AppendList(FString& Text, const TCHAR* Key, const TArray<FName>& Ids)
		{
			FString Joined;
			for (const FName Id : Ids)
			{
				if (!Joined.IsEmpty())
				{
					Joined += TEXT(",");
				}
				Joined += Id.ToString();
			}
			AppendLine(Text, Key, Joined);
		}
	} // namespace

	FString SerializeProgress(const FProgress& Progress, const FGameCatalog& Catalog)
	{
		namespace K = SaveKeys;
		FString Text;
		AppendLine(Text, K::Version, FString::FromInt(SaveVersion));
		AppendLine(Text, K::Character, Progress.Character.ToString());
		AppendLine(Text, K::Zone, Progress.Place.Zone.ToString());
		AppendLine(Text, K::Entry, Progress.Place.Entry.ToString());
		AppendLine(Text, K::Beacon, Progress.Beacon.IsNone() ? FString() : Progress.Beacon.ToString());
		AppendLine(Text, K::Health, FString::FromInt(Progress.Quarters));
		// In the order of the data, so the same progress always gives the same text.
		for (const FItemDef& Item : Catalog.Items)
		{
			AppendLine(Text, *(FString(K::ItemPrefix) + Item.Id.ToString()), FString::FromInt(Progress.Inventory.Count(Item.Id)));
		}
		AppendList(Text, K::Chests, Progress.Chests);
		AppendList(Text, K::Puzzles, Progress.Puzzles);
		AppendList(Text, K::Gates, Progress.Gates);
		AppendList(Text, K::Flags, Progress.Flags);
		AppendList(Text, K::Abilities, Progress.Abilities);
		AppendList(Text, K::Bosses, Progress.Bosses);
		AppendList(Text, K::Talismans, Progress.Talismans);
		for (const FShopEntry& Entry : Catalog.Shop)
		{
			if (const int32* Times = Progress.Purchases.Find(Entry.Id))
			{
				AppendLine(Text, *(FString(K::BoughtPrefix) + Entry.Id.ToString()), FString::FromInt(*Times));
			}
		}
		// Last line: without it the text was cut short.
		AppendLine(Text, K::End, TEXT("1"));
		return Text;
	}
} // namespace Ceniza
