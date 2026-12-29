#include "CenizaSave.h"

#include "CenizaSaveKeys.h"
#include "CenizaSaveRepair.h"
#include "CenizaSettingsText.h"
#include "CenizaWorld.h"

namespace Ceniza
{
	namespace
	{
		/** `key=value` lines. A line without '=' or a repeated key is counted and ignored. */
		FSaveValues SplitSaveLines(const FString& Text, int32& Repaired)
		{
			FSaveValues Values;
			TArray<FString> Lines;
			Text.ParseIntoArrayLines(Lines, true);
			for (const FString& Line : Lines)
			{
				FString Key;
				FString Value;
				if (!Line.Split(TEXT("="), &Key, &Value))
				{
					++Repaired;
					continue;
				}
				Key.TrimStartAndEndInline();
				Value.TrimStartAndEndInline();
				if (Key.IsEmpty() || Values.Contains(Key))
				{
					++Repaired;
					continue;
				}
				Values.Add(MoveTemp(Key), MoveTemp(Value));
			}
			return Values;
		}

		/** Reads the values of the current version field by field, taking each one out as it is used. */
		class FSaveReader
		{
		public:
			FSaveReader(FSaveValues& InValues, const FGameCatalog& InCatalog, FSaveParseResult& InResult)
				: Values(InValues), Catalog(InCatalog), Result(InResult)
			{
			}

			void Read()
			{
				ReadPlace();
				ReadItems();
				ReadHealth();
				namespace K = SaveKeys;
				FProgress& Progress = Result.Progress;
				ReadList(K::Chests, Progress.Chests, [this](FName Id) { return Catalog.FindChest(Id) != nullptr; });
				ReadList(K::Puzzles, Progress.Puzzles, [this](FName Id) { return Catalog.FindPuzzle(Id) != nullptr; });
				ReadList(K::Gates, Progress.Gates, [this](FName Id) { return Catalog.FindGate(Id) != nullptr; });
				ReadList(K::Flags, Progress.Flags, [](FName Id) { return IsStoryFlag(Id); });
				ReadList(K::Abilities, Progress.Abilities, [](FName Id) { return IsAbility(Id); });
				ReadList(K::Bosses, Progress.Bosses, [](FName Id) { return IsBoss(Id); });
				ReadTalismans();
				ReadPurchases();
				// What is left is not part of the format.
				Result.RepairedFields += Values.Num();
			}

		private:
			bool Take(const FString& Key, FString& Out) { return Values.RemoveAndCopyValue(Key, Out); }

			/** The name of an id of the data; NAME_None if no such name exists (the file never adds names). */
			static FName ToId(const FString& Text)
			{
				return Text.IsEmpty() || Text.Len() >= NAME_SIZE ? FName() : FName(*Text, FNAME_Find);
			}

			void ReadPlace()
			{
				FString Zone;
				FString Entry;
				Take(SaveKeys::Zone, Zone);
				Take(SaveKeys::Entry, Entry);
				const FZoneDef* Def = Catalog.FindZone(ToId(Zone));
				if (!Def)
				{
					++Result.RepairedFields;
				}
				else if (Def->Entries.Contains(ToId(Entry)))
				{
					Result.Progress.Place = {Def->Id, ToId(Entry)};
				}
				else
				{
					++Result.RepairedFields;
					if (!Def->Entries.IsEmpty())
					{
						Result.Progress.Place = {Def->Id, Def->Entries[0]};
					}
				}

				FString Beacon;
				const bool bHasBeacon = Take(SaveKeys::Beacon, Beacon);
				if (bHasBeacon && !Beacon.IsEmpty() && Catalog.FindBeacon(ToId(Beacon)))
				{
					Result.Progress.Beacon = ToId(Beacon);
				}
				else if (!bHasBeacon || !Beacon.IsEmpty())
				{
					++Result.RepairedFields;
				}
			}

			/** A whole number within [Min, Max]; anything else is counted and takes the nearest safe value. */
			int32 ReadNumber(const FString& Key, int32 Min, int32 Max, int32 Fallback)
			{
				FString Text;
				int32 Value = 0;
				if (!Take(Key, Text) || !SettingsText::TryParseInt(Text, Value))
				{
					++Result.RepairedFields;
					return Fallback;
				}
				if (Value < Min || Value > Max)
				{
					++Result.RepairedFields;
				}
				return FMath::Clamp(Value, Min, Max);
			}

			void ReadItems()
			{
				for (const FItemDef& Item : Catalog.Items)
				{
					const int32 Min = MinItemCount(Item.Type);
					const int32 Count =
						ReadNumber(FString(SaveKeys::ItemPrefix) + Item.Id.ToString(), Min, FMath::Max(Item.MaxCount, Min), Min);
					Result.Progress.Inventory.Set(Item, Count);
				}
			}

			void ReadHealth()
			{
				// The limit depends on the fragments, so the items are read first. Zero would fall again on loading.
				const int32 Max = MaxQuarters(Result.Progress, Catalog);
				Result.Progress.Quarters = ReadNumber(SaveKeys::Health, 1, Max, Max);
			}

			template<typename TIsKnown>
			void ReadList(const TCHAR* Key, TArray<FName>& Out, TIsKnown IsKnown)
			{
				FString Text;
				if (!Take(Key, Text))
				{
					++Result.RepairedFields;
					return;
				}
				TArray<FString> Parts;
				Text.ParseIntoArray(Parts, TEXT(","), true);
				for (const FString& Part : Parts)
				{
					const FName Id = ToId(Part.TrimStartAndEnd());
					if (!Id.IsNone() && IsKnown(Id) && !Out.Contains(Id))
					{
						Out.Add(Id);
					}
					else
					{
						++Result.RepairedFields;
					}
				}
			}

			/** The worn talismans: owned ones only, so the items are read first; none repeated and no more than the slots. */
			void ReadTalismans()
			{
				FString Text;
				if (!Take(SaveKeys::Talismans, Text) || Text.Len() > SaveMaxTalismanListLength)
				{
					++Result.RepairedFields;
					return;
				}
				TArray<FString> Parts;
				Text.ParseIntoArray(Parts, TEXT(","), true);
				for (const FString& Part : Parts)
				{
					if (EquipTalisman(Result.Progress, Catalog, ToId(Part.TrimStartAndEnd())) != ETalismanResult::Ok)
					{
						++Result.RepairedFields;
					}
				}
			}

			void ReadPurchases()
			{
				for (const FShopEntry& Entry : Catalog.Shop)
				{
					const FString Key = FString(SaveKeys::BoughtPrefix) + Entry.Id.ToString();
					if (Entry.Stock > 0 && Values.Contains(Key))
					{
						const int32 Times = ReadNumber(Key, 0, Entry.Stock, 0);
						if (Times > 0)
						{
							Result.Progress.Purchases.Add(Entry.Id, Times);
						}
					}
				}
			}

			FSaveValues& Values;
			const FGameCatalog& Catalog;
			FSaveParseResult& Result;
		};

		/** Runs the steps from Version up to the current one. False if one is missing. */
		bool Migrate(FSaveValues& Values, int32 Version, TConstArrayView<FSaveMigrationStep> Migrations)
		{
			for (int32 From = Version; From < SaveVersion; ++From)
			{
				const FSaveMigrationStep* Step =
					Migrations.FindByPredicate([From](const FSaveMigrationStep& Candidate) { return Candidate.From == From; });
				if (!Step || !Step->Apply)
				{
					return false;
				}
				Step->Apply(Values);
			}
			return true;
		}
		/** Version 1 (before the marsh and the cave) had no abilities nor bosses: a game from it starts with none. */
		void AddAbilitiesAndBosses(FSaveValues& Values)
		{
			Values.Add(SaveKeys::Abilities, FString());
			Values.Add(SaveKeys::Bosses, FString());
		}

		/**
		 * Version 2 had one talisman, of Embers, which worked by being carried: it comes worn. The other five are not had. What
		 * an old text says about the new keys is not taken.
		 */
		void AddTalismans(FSaveValues& Values)
		{
			const FName Added[] = {
				ItemIds::SparkAmulet, ItemIds::FirmStone, ItemIds::SeekerPendant, ItemIds::EchoSeal, ItemIds::BreakShard};
			for (const FName Id : Added)
			{
				Values.Add(FString(SaveKeys::ItemPrefix) + Id.ToString(), TEXT("0"));
			}
			const FString* Carried = Values.Find(FString(SaveKeys::ItemPrefix) + ItemIds::Talisman.ToString());
			int32 Count = 0;
			const bool bWorn = Carried && SettingsText::TryParseInt(*Carried, Count) && Count > 0;
			Values.Add(SaveKeys::Talismans, bWorn ? ItemIds::Talisman.ToString() : FString());
		}
	} // namespace

	TConstArrayView<FSaveMigrationStep> GetSaveMigrations()
	{
		// One step per change of format: add {From, Apply} here.
		static const FSaveMigrationStep Steps[] = {{1, &AddAbilitiesAndBosses}, {2, &AddTalismans}};
		return Steps;
	}

	FSaveParseResult ParseProgress(const FString& Text, const FGameCatalog& Catalog, TConstArrayView<FSaveMigrationStep> Migrations)
	{
		const FName FirstCharacter = Catalog.Characters.IsEmpty() ? FName() : Catalog.Characters[0];
		FSaveParseResult Result;
		Result.Progress = NewProgress(Catalog, FirstCharacter);

		FSaveParseResult Corrupt = Result;
		Corrupt.bWasCorrupt = true;
		if (Text.Len() > SaveMaxRawLength || Text.TrimStartAndEnd().IsEmpty() || !SettingsText::IsPlainText(Text))
		{
			return Corrupt;
		}

		FSaveValues Values = SplitSaveLines(Text, Result.RepairedFields);

		// The version decides how to read the rest: without a valid one the text cannot be trusted.
		FString RawVersion;
		int32 Version = 0;
		if (!Values.RemoveAndCopyValue(SaveKeys::Version, RawVersion) || !SettingsText::TryParseInt(RawVersion, Version) || Version < 0 ||
			Version > SaveVersion || !Migrate(Values, Version, Migrations))
		{
			return Corrupt;
		}
		Result.SourceVersion = Version;
		Result.bMigrated = Version < SaveVersion;

		FString End;
		FString Character;
		if (!Values.RemoveAndCopyValue(SaveKeys::End, End) || !Values.RemoveAndCopyValue(SaveKeys::Character, Character))
		{
			return Corrupt;
		}
		const FName* Known =
			Catalog.Characters.FindByPredicate([&Character](FName Id) { return Id.ToString().Equals(Character, ESearchCase::IgnoreCase); });
		if (!Known)
		{
			// Without knowing who is played the game cannot go on.
			return Corrupt;
		}
		Result.Progress = NewProgress(Catalog, *Known);

		FSaveReader(Values, Catalog, Result).Read();

		// A solved puzzle or a set flag always has its gate open...
		TArray<FName> Opened;
		RefreshGates(Result.Progress, Catalog, Opened);
		// ...and nothing impossible is kept: the player is never left where it cannot be.
		Result.RepairedFields += RepairProgress(Result.Progress, Catalog);
		RefreshGates(Result.Progress, Catalog, Opened);
		return Result;
	}
} // namespace Ceniza
