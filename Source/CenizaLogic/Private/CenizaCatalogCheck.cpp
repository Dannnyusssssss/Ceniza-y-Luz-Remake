#include "CenizaCatalog.h"
#include "CenizaCatalogShapeCheck.h"

namespace Ceniza
{
	namespace
	{
		class FCatalogChecker
		{
		public:
			FCatalogChecker(const FGameCatalog& InCatalog, TArray<FString>& InErrors) : Catalog(InCatalog), Errors(InErrors) {}

			void Run()
			{
				CheckItems();
				CheckShop();
				CheckChests();
				CheckPlaces();
				CheckGates();
				CheckPuzzles();
				CheckZoneThings();
				CheckDialogues();
				CheckRules();
			}

		private:
			void Expect(bool bCondition, const TCHAR* Table, FName Id, const TCHAR* Problem)
			{
				if (!bCondition)
				{
					Errors.Add(FString::Printf(TEXT("%s %s: %s"), Table, *Id.ToString(), Problem));
				}
			}

			template<typename TDef>
			void CheckUniqueIds(const TArray<TDef>& Defs, const TCHAR* Table)
			{
				TSet<FName> Seen;
				for (const TDef& Def : Defs)
				{
					bool bRepeated = false;
					Seen.Add(Def.Id, &bRepeated);
					Expect(!bRepeated && !Def.Id.IsNone(), Table, Def.Id, TEXT("id empty or repeated"));
				}
			}

			bool HasEntry(FName Zone, FName Entry) const
			{
				const FZoneDef* Def = Catalog.FindZone(Zone);
				return Def && Def->Entries.Contains(Entry);
			}

			void CheckItems()
			{
				CheckUniqueIds(Catalog.Items, TEXT("Item"));
				for (const FItemDef& Item : Catalog.Items)
				{
					Expect(Item.MaxCount >= 1, TEXT("Item"), Item.Id, TEXT("MaxCount below 1"));
				}
				for (const EItemType Type : {EItemType::Currency, EItemType::Potion, EItemType::Temple, EItemType::HeartFragment})
				{
					int32 Count = 0;
					for (const FItemDef& Item : Catalog.Items)
					{
						Count += Item.Type == Type ? 1 : 0;
					}
					Expect(Count == 1, TEXT("Item"), FName(TEXT("types")),
						TEXT("there must be exactly one currency, potion, temple and heart fragment"));
				}
			}

			void CheckShop()
			{
				CheckUniqueIds(Catalog.Shop, TEXT("Shop"));
				for (const FShopEntry& Entry : Catalog.Shop)
				{
					const FItemDef* Item = Catalog.FindItem(Entry.Item);
					Expect(Item != nullptr, TEXT("Shop"), Entry.Id, TEXT("unknown item"));
					Expect(Entry.Price > 0, TEXT("Shop"), Entry.Id, TEXT("price must be above 0"));
					Expect(Entry.Stock == -1 || Entry.Stock > 0, TEXT("Shop"), Entry.Id, TEXT("stock must be -1 or above 0"));
					if (Item)
					{
						const bool bLevelOk = Item->Type == EItemType::Temple
												  ? Entry.TempleLevel >= 2 && Entry.TempleLevel <= Item->MaxCount
												  : Entry.TempleLevel == 0;
						Expect(bLevelOk, TEXT("Shop"), Entry.Id, TEXT("temple level out of place"));
					}
				}
			}

			void CheckChests()
			{
				CheckUniqueIds(Catalog.Chests, TEXT("Chest"));
				for (const FChestDef& Chest : Catalog.Chests)
				{
					const FItemDef* Item = Catalog.FindItem(Chest.Item);
					Expect(Item != nullptr, TEXT("Chest"), Chest.Id, TEXT("unknown item"));
					Expect(Catalog.FindZone(Chest.Zone) != nullptr, TEXT("Chest"), Chest.Id, TEXT("unknown zone"));
					Expect(Chest.Amount >= 1 && (!Item || Chest.Amount <= Item->MaxCount), TEXT("Chest"), Chest.Id,
						TEXT("amount out of range"));
				}
			}

			void CheckPlaces()
			{
				CheckUniqueIds(Catalog.Zones, TEXT("Zone"));
				CheckUniqueIds(Catalog.Beacons, TEXT("Beacon"));
				Expect(HasEntry(Catalog.StartZone, Catalog.StartEntry), TEXT("Zone"), Catalog.StartZone, TEXT("bad start place"));
				for (const FBeaconDef& Beacon : Catalog.Beacons)
				{
					Expect(HasEntry(Beacon.Zone, Beacon.Entry), TEXT("Beacon"), Beacon.Id, TEXT("unknown zone or arrival point"));
				}
			}

			void CheckGates()
			{
				CheckUniqueIds(Catalog.Gates, TEXT("Gate"));
				for (const FGateDef& Gate : Catalog.Gates)
				{
					Expect(Catalog.FindZone(Gate.Zone) != nullptr, TEXT("Gate"), Gate.Id, TEXT("unknown zone"));
					const FItemDef* Key = Catalog.FindItem(Gate.Target);
					const bool bTargetOk = (Gate.Kind == EGateKind::Flag && IsStoryFlag(Gate.Target)) ||
										   (Gate.Kind == EGateKind::Puzzle && Catalog.FindPuzzle(Gate.Target)) ||
										   (Gate.Kind == EGateKind::Key && Key && Key->Type == EItemType::Key) ||
										   (Gate.Kind == EGateKind::Shatter && Gate.Target.IsNone()) ||
										   (Gate.Kind == EGateKind::Boss && IsBoss(Gate.Target) && Catalog.bHasGuardian) ||
										   (Gate.Kind == EGateKind::Sealed && !Gate.Target.IsNone());
					Expect(bTargetOk, TEXT("Gate"), Gate.Id, TEXT("unknown flag, puzzle, key or boss"));
				}
			}

			void CheckPuzzles()
			{
				CheckUniqueIds(Catalog.Puzzles, TEXT("Puzzle"));
				for (const FPuzzleDef& Puzzle : Catalog.Puzzles)
				{
					Expect(Catalog.FindZone(Puzzle.Zone) != nullptr, TEXT("Puzzle"), Puzzle.Id, TEXT("unknown zone"));
					Expect(!Puzzle.HintSign.IsNone(), TEXT("Puzzle"), Puzzle.Id, TEXT("no hint in sight"));
					if (Puzzle.Kind == EPuzzleKind::Sequence)
					{
						bool bOrderOk = !Puzzle.Order.IsEmpty() && !Puzzle.Switches.IsEmpty();
						for (const FName Switch : Puzzle.Order)
						{
							bOrderOk = bOrderOk && Puzzle.Switches.Contains(Switch);
						}
						Expect(bOrderOk, TEXT("Puzzle"), Puzzle.Id, TEXT("the order must use its own switches"));
						continue;
					}
					CheckGrid(Puzzle);
				}
			}

			void CheckGrid(const FPuzzleDef& Puzzle)
			{
				Expect(Puzzle.Cols > 0 && Puzzle.Rows > 0 && Puzzle.CellSize > 0.0, TEXT("Puzzle"), Puzzle.Id, TEXT("empty grid"));
				Expect(!Puzzle.Plates.IsEmpty() && Puzzle.Plates.Num() <= Puzzle.Blocks.Num(), TEXT("Puzzle"), Puzzle.Id,
					TEXT("it needs plates and a block for each"));
				const auto Inside = [&Puzzle](FIntPoint Cell)
				{ return Cell.X >= 0 && Cell.Y >= 0 && Cell.X < Puzzle.Cols && Cell.Y < Puzzle.Rows; };
				for (const FIntPoint& Solid : Puzzle.Solids)
				{
					Expect(Inside(Solid) && !Puzzle.Blocks.Contains(Solid) && !Puzzle.Plates.Contains(Solid), TEXT("Puzzle"), Puzzle.Id,
						TEXT("a rock out of the grid or on a block or plate"));
				}
				for (const FIntPoint& Block : Puzzle.Blocks)
				{
					Expect(Inside(Block), TEXT("Puzzle"), Puzzle.Id, TEXT("a block out of the grid"));
				}
				for (const FIntPoint& Plate : Puzzle.Plates)
				{
					Expect(Inside(Plate), TEXT("Puzzle"), Puzzle.Id, TEXT("a plate out of the grid"));
				}
			}

			void CheckZoneThings()
			{
				CheckUniqueIds(Catalog.Exits, TEXT("Exit"));
				CheckUniqueIds(Catalog.Signs, TEXT("Sign"));
				CheckUniqueIds(Catalog.EnemyGroups, TEXT("EnemyGroup"));
				for (const FExitDef& Exit : Catalog.Exits)
				{
					Expect(Catalog.FindZone(Exit.Zone) && HasEntry(Exit.ToZone, Exit.ToEntry), TEXT("Exit"), Exit.Id,
						TEXT("unknown zone or arrival point"));
				}
				for (const FSignDef& Sign : Catalog.Signs)
				{
					Expect(Catalog.FindZone(Sign.Zone) && !Sign.TextKey.IsNone(), TEXT("Sign"), Sign.Id, TEXT("unknown zone or no text"));
				}
				for (const FEnemyGroupDef& Group : Catalog.EnemyGroups)
				{
					Expect(Catalog.FindZone(Group.Zone) && !Group.Kinds.IsEmpty() && Group.Spread >= 0.0, TEXT("EnemyGroup"), Group.Id,
						TEXT("unknown zone, empty or negative spread"));
				}
			}

			void CheckDialogues()
			{
				TSet<FName> Speaking;
				TSet<FString> Seen;
				for (const FDialogueLine& Line : Catalog.Dialogues)
				{
					Speaking.Add(Line.Npc);
					Expect(Catalog.Npcs.Contains(Line.Npc), TEXT("Dialogue"), Line.Npc, TEXT("unknown villager"));
					Expect(Line.Speaker == Line.Npc || Line.Speaker == DialogueIds::Player, TEXT("Dialogue"), Line.Npc,
						TEXT("the speaker must be the villager or the player"));
					Expect(!Line.TextKeyAlba.IsNone() && !Line.TextKeyCiro.IsNone(), TEXT("Dialogue"), Line.Npc, TEXT("line without text"));
					bool bRepeated = false;
					Seen.Add(
						FString::Printf(TEXT("%s/%d/%d"), *Line.Npc.ToString(), static_cast<int32>(Line.State), Line.Line), &bRepeated);
					Expect(!bRepeated, TEXT("Dialogue"), Line.Npc, TEXT("line number repeated"));
				}
				for (const FName Npc : Speaking)
				{
					for (const EDialogueState State : {EDialogueState::Before, EDialogueState::After, EDialogueState::Finished})
					{
						const bool bHas = Catalog.Dialogues.ContainsByPredicate(
							[Npc, State](const FDialogueLine& Line) { return Line.Npc == Npc && Line.State == State; });
						Expect(bHas, TEXT("Dialogue"), Npc, TEXT("a state has no lines"));
					}
				}
			}

			void CheckRules()
			{
				const FEconomyRules& Rules = Catalog.Economy;
				const FName Id(TEXT("rules"));
				const FItemDef* Temple = Catalog.FindItemOfType(EItemType::Temple);
				Expect(!Temple || Rules.TempleDamageFactors.Num() == Temple->MaxCount, TEXT("Economy"), Id,
					TEXT("one damage factor per temple level"));
				Expect(Rules.BeaconHealFraction >= 0.0 && Rules.BeaconHealFraction <= 1.0, TEXT("Economy"), Id, TEXT("beacon heal"));
				Expect(Rules.ShopSellFactor >= 0.0 && Rules.ShopSellFactor <= 1.0, TEXT("Economy"), Id, TEXT("sell factor"));
				Expect(Rules.FragmentsPerHeart >= 1, TEXT("Economy"), Id, TEXT("fragments per heart"));
				Expect(Catalog.Health.StartHearts >= 1, TEXT("Economy"), Id, TEXT("starting hearts"));
				Expect(Catalog.Interact.Reach > 0.0, TEXT("Economy"), Id, TEXT("interaction reach"));
				Expect(!Catalog.Characters.IsEmpty(), TEXT("Economy"), Id, TEXT("no characters"));
			}

			const FGameCatalog& Catalog;
			TArray<FString>& Errors;
		};
	} // namespace

	bool ValidateCatalog(const FGameCatalog& Catalog, TArray<FString>& OutErrors)
	{
		const int32 Before = OutErrors.Num();
		FCatalogChecker(Catalog, OutErrors).Run();
		CheckCatalogShapes(Catalog, OutErrors);
		return OutErrors.Num() == Before;
	}
} // namespace Ceniza
