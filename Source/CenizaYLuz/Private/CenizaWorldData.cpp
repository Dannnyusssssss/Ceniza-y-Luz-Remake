#include "CenizaWorldData.h"

#include "CenizaBalance.h"
#include "CenizaDataRows.h"
#include "CenizaWorldRows.h"
#include "Engine/DataTable.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaWorldData, Log, All);

namespace CenizaWorldData
{
	namespace
	{
		/** Temple levels with a damage factor row in DT_Balance (Temple.DamageFactor1..N). */
		constexpr int32 TempleLevelRows = 5;

		void ReportWorldError(const FString& Message, TArray<FString>* OutErrors)
		{
			UE_LOG(LogCenizaWorldData, Error, TEXT("%s"), *Message);
			if (OutErrors)
			{
				OutErrors->Add(Message);
			}
		}

		/** The value of a balance row within its range; else an error, false and the fallback stays. */
		bool ReadWorldNumber(const UDataTable& Table, const FString& Name, double& Out, TArray<FString>* OutErrors)
		{
			const FCenizaBalanceRow* Row = Table.FindRow<FCenizaBalanceRow>(FName(*Name), TEXT("WorldData"), false);
			if (!Row || !FMath::IsFinite(Row->Value) || Row->Value < Row->Min || Row->Value > Row->Max)
			{
				ReportWorldError(FString::Printf(TEXT("Balance row %s is missing or out of range."), *Name), OutErrors);
				return false;
			}
			Out = Row->Value;
			return true;
		}

		void ReadRules(const UDataTable& Balance, Ceniza::FGameCatalog& Out, TArray<FString>* OutErrors)
		{
			Ceniza::FEconomyRules& Economy = Out.Economy;
			Ceniza::FInteractRules& Interact = Out.Interact;
			const auto Read = [&Balance, OutErrors](const TCHAR* Name, double Fallback)
			{
				double Value = Fallback;
				ReadWorldNumber(Balance, Name, Value, OutErrors);
				return Value;
			};

			Economy.BeaconHealFraction = Read(TEXT("Beacon.HealFraction"), 1.0);
			Economy.PotionHealQuarters = FMath::RoundToInt32(Read(TEXT("Potion.HealQuarters"), 0.0));
			Economy.ShopSellFactor = Read(TEXT("Shop.SellFactor"), 0.0);
			Economy.TempleOverflowSparks = FMath::RoundToInt32(Read(TEXT("Temple.OverflowSparks"), 0.0));
			Economy.TalismanDodgeCooldownFactor = Read(TEXT("Talisman.DodgeCooldownFactor"), 1.0);
			Economy.FragmentsPerHeart = FMath::RoundToInt32(Read(TEXT("Heart.FragmentsPerHeart"), 4.0));
			Economy.TempleDamageFactors.Reset();
			for (int32 Level = 1; Level <= TempleLevelRows; ++Level)
			{
				Economy.TempleDamageFactors.Add(Read(*FString::Printf(TEXT("Temple.DamageFactor%d"), Level), 1.0));
			}
			Interact.Reach = Read(TEXT("Interact.Reach"), 0.0);
			Interact.ExtraReach = Read(TEXT("Interact.ExtraReach"), 0.0);
			Interact.GateReachFactor = Read(TEXT("Interact.GateReachFactor"), 0.0);
			Interact.BlockReachFactor = Read(TEXT("Interact.BlockReachFactor"), 0.0);
			Interact.AltarExtraReach = Read(TEXT("Interact.AltarExtraReach"), 0.0);

			Ceniza::FSparkParams& Sparks = Out.Sparks;
			Sparks.MagnetRadius = Read(TEXT("Spark.MagnetRadius"), 0.0);
			Sparks.MagnetSpeed = Read(TEXT("Spark.MagnetSpeed"), 0.0);
			Sparks.PickupRadius = Read(TEXT("Spark.PickupRadius"), 0.0);
			Sparks.SettleTime = Read(TEXT("Spark.SettleTime"), 0.0);
			Sparks.Lifetime = Read(TEXT("Spark.Lifetime"), 0.0);
			Sparks.BurstSpeed = Read(TEXT("Spark.BurstSpeed"), 0.0);
		}

		/** Calls Convert for every row; a row it refuses is reported. */
		template<typename TRow, typename TConvert>
		void ForEachWorldRow(const UDataTable& Table, TArray<FString>* OutErrors, TConvert Convert)
		{
			if (Table.GetRowStruct() != TRow::StaticStruct())
			{
				ReportWorldError(FString::Printf(TEXT("%s has the wrong row struct."), *Table.GetName()), OutErrors);
				return;
			}
			for (const TPair<FName, uint8*>& Pair : Table.GetRowMap())
			{
				if (!Convert(Pair.Key, *reinterpret_cast<const TRow*>(Pair.Value)))
				{
					ReportWorldError(
						FString::Printf(TEXT("%s: row %s cannot be read."), *Table.GetName(), *Pair.Key.ToString()), OutErrors);
				}
			}
		}

		TArray<FName> ParseIds(const FString& Text)
		{
			TArray<FString> Parts;
			Text.ParseIntoArray(Parts, TEXT(";"), true);
			TArray<FName> Ids;
			for (const FString& Part : Parts)
			{
				Ids.Add(FName(*Part));
			}
			return Ids;
		}

		bool ConvertPuzzle(FName Id, const FCenizaPuzzleRow& Row, Ceniza::FPuzzleDef& Out)
		{
			Out.Id = Id;
			Out.Zone = Row.Zone;
			Out.HintSign = Row.HintSign;
			if (Row.Kind == TEXT("sequence"))
			{
				Out.Kind = Ceniza::EPuzzleKind::Sequence;
				Out.Switches = ParseIds(Row.Switches);
				Out.Order = ParseIds(Row.Order);
				Out.Symbols = ParseIds(Row.Symbols);
				return true;
			}
			Out.Kind = Ceniza::EPuzzleKind::Blocks;
			Out.Origin = FVector2D(Row.OriginX, Row.OriginY);
			Out.CellSize = Row.CellSize;
			Out.Cols = Row.Cols;
			Out.Rows = Row.Rows;
			return Row.Kind == TEXT("blocks") && ParseCells(Row.Solids, Out.Solids) && ParseCells(Row.Blocks, Out.Blocks) &&
				   ParseCells(Row.Plates, Out.Plates);
		}

		bool ConvertGateKind(FName Text, Ceniza::EGateKind& Out)
		{
			if (Text == TEXT("flag"))
			{
				Out = Ceniza::EGateKind::Flag;
			}
			else if (Text == TEXT("puzzle"))
			{
				Out = Ceniza::EGateKind::Puzzle;
			}
			else if (Text == TEXT("key"))
			{
				Out = Ceniza::EGateKind::Key;
			}
			else
			{
				return false;
			}
			return true;
		}

		void ReadEconomyTables(const FCenizaWorldTables& Tables, Ceniza::FGameCatalog& Out, TArray<FString>* OutErrors)
		{
			ForEachWorldRow<FCenizaItemRow>(*Tables.Items, OutErrors,
				[&Out](FName Id, const FCenizaItemRow& Row)
				{
					Ceniza::FItemDef Def{Id, Ceniza::EItemType::Currency, Row.MaxCount, Row.Sellable, Row.NameKey, Row.DescriptionKey};
					if (!Ceniza::ParseItemType(Row.Type.ToString(), Def.Type))
					{
						return false;
					}
					Out.Items.Add(Def);
					return true;
				});
			ForEachWorldRow<FCenizaShopRow>(*Tables.Shop, OutErrors,
				[&Out](FName Id, const FCenizaShopRow& Row)
				{
					Out.Shop.Add({Id, Row.Vendor, Row.Item, Row.Price, Row.TempleLevel, Row.Stock, Row.Order});
					return true;
				});
			ForEachWorldRow<FCenizaChestRow>(*Tables.Chests, OutErrors,
				[&Out](FName Id, const FCenizaChestRow& Row)
				{
					Out.Chests.Add({Id, Row.Zone, Row.Item, Row.Amount});
					return true;
				});
		}

		void ReadStoryTables(const FCenizaWorldTables& Tables, Ceniza::FGameCatalog& Out, TArray<FString>* OutErrors)
		{
			ForEachWorldRow<FCenizaCharacterRow>(*Tables.Characters, OutErrors,
				[&Out](FName Id, const FCenizaCharacterRow&)
				{
					Out.Characters.Add(Id);
					return true;
				});
			ForEachWorldRow<FCenizaNpcRow>(*Tables.Npcs, OutErrors,
				[&Out](FName Id, const FCenizaNpcRow&)
				{
					Out.Npcs.Add(Id);
					return true;
				});
			ForEachWorldRow<FCenizaDialogueRow>(*Tables.Dialogues, OutErrors,
				[&Out](FName, const FCenizaDialogueRow& Row)
				{
					Ceniza::FDialogueLine Line{
						Row.Npc, Ceniza::EDialogueState::Before, Row.Line, Row.Speaker, Row.TextKeyAlba, Row.TextKeyCiro};
					if (!Ceniza::ParseDialogueState(Row.State.ToString(), Line.State))
					{
						return false;
					}
					Out.Dialogues.Add(Line);
					return true;
				});
		}

		void ReadPlaceTables(const FCenizaWorldTables& Tables, Ceniza::FGameCatalog& Out, TArray<FString>* OutErrors)
		{
			ForEachWorldRow<FCenizaZoneRow>(*Tables.Zones, OutErrors,
				[&Out](FName Id, const FCenizaZoneRow& Row)
				{
					Out.Zones.Add({Id, Row.NameKey, ParseIds(Row.Entries)});
					if (!Row.StartEntry.IsNone())
					{
						Out.StartZone = Id;
						Out.StartEntry = Row.StartEntry;
					}
					return true;
				});
			ForEachWorldRow<FCenizaBeaconRow>(*Tables.Beacons, OutErrors,
				[&Out](FName Id, const FCenizaBeaconRow& Row)
				{
					Out.Beacons.Add({Id, Row.Zone, Row.Entry});
					return true;
				});
			ForEachWorldRow<FCenizaGateRow>(*Tables.Gates, OutErrors,
				[&Out](FName Id, const FCenizaGateRow& Row)
				{
					Ceniza::FGateDef Def{Id, Row.Zone, Ceniza::EGateKind::Flag, Row.Target};
					if (!ConvertGateKind(Row.Kind, Def.Kind))
					{
						return false;
					}
					Out.Gates.Add(Def);
					return true;
				});
			ForEachWorldRow<FCenizaPuzzleRow>(*Tables.Puzzles, OutErrors,
				[&Out](FName Id, const FCenizaPuzzleRow& Row)
				{
					Ceniza::FPuzzleDef Def;
					if (!ConvertPuzzle(Id, Row, Def))
					{
						return false;
					}
					Out.Puzzles.Add(MoveTemp(Def));
					return true;
				});
			ForEachWorldRow<FCenizaExitRow>(*Tables.Exits, OutErrors,
				[&Out](FName Id, const FCenizaExitRow& Row)
				{
					Out.Exits.Add({Id, Row.Zone, Row.ToZone, Row.ToEntry});
					return true;
				});
			ForEachWorldRow<FCenizaSignRow>(*Tables.Signs, OutErrors,
				[&Out](FName Id, const FCenizaSignRow& Row)
				{
					Out.Signs.Add({Id, Row.Zone, Row.TextKey});
					return true;
				});
			ForEachWorldRow<FCenizaEnemyGroupRow>(*Tables.EnemyGroups, OutErrors,
				[&Out](FName Id, const FCenizaEnemyGroupRow& Row)
				{
					Out.EnemyGroups.Add({Id, Row.Zone, Row.Spread, ParseIds(Row.Kinds)});
					return true;
				});
		}
	} // namespace

	bool ParseCells(const FString& Text, TArray<FIntPoint>& Out)
	{
		Out.Reset();
		TArray<FString> Cells;
		Text.ParseIntoArray(Cells, TEXT(";"), true);
		for (const FString& Cell : Cells)
		{
			FString Col;
			FString Row;
			if (!Cell.Split(TEXT(":"), &Col, &Row) || !Col.IsNumeric() || !Row.IsNumeric())
			{
				return false;
			}
			Out.Add(FIntPoint(FCString::Atoi(*Col), FCString::Atoi(*Row)));
		}
		return true;
	}

	void GetRequiredRows(TArray<FName>& Out)
	{
		for (const TCHAR* Name : {TEXT("Beacon.HealFraction"), TEXT("Potion.HealQuarters"), TEXT("Shop.SellFactor"),
				 TEXT("Temple.OverflowSparks"), TEXT("Talisman.DodgeCooldownFactor"), TEXT("Heart.FragmentsPerHeart"),
				 TEXT("Interact.Reach"), TEXT("Interact.ExtraReach"), TEXT("Interact.GateReachFactor"), TEXT("Interact.BlockReachFactor"),
				 TEXT("Interact.AltarExtraReach"), TEXT("Spark.MagnetRadius"), TEXT("Spark.MagnetSpeed"), TEXT("Spark.PickupRadius"),
				 TEXT("Spark.SettleTime"), TEXT("Spark.Lifetime"), TEXT("Spark.BurstSpeed")})
		{
			Out.Add(Name);
		}
		for (int32 Level = 1; Level <= TempleLevelRows; ++Level)
		{
			Out.Add(FName(*FString::Printf(TEXT("Temple.DamageFactor%d"), Level)));
		}
	}

	bool LoadTables(FCenizaWorldTables& Out, TArray<FString>* OutErrors)
	{
		bool bAll = true;
		const auto Load = [&bAll, OutErrors](const TCHAR* Name)
		{
			const FString Path = FString::Printf(TEXT("/Game/Data/%s.%s"), Name, Name);
			const UDataTable* Table = LoadObject<UDataTable>(nullptr, *Path);
			if (!Table)
			{
				ReportWorldError(FString::Printf(TEXT("%s is missing: run the data import."), Name), OutErrors);
				bAll = false;
			}
			return Table;
		};
		Out.Balance = Load(TEXT("DT_Balance"));
		Out.Characters = Load(TEXT("DT_Characters"));
		Out.Items = Load(TEXT("DT_Items"));
		Out.Shop = Load(TEXT("DT_Shop"));
		Out.Chests = Load(TEXT("DT_Chests"));
		Out.Npcs = Load(TEXT("DT_Npcs"));
		Out.Dialogues = Load(TEXT("DT_Dialogues"));
		Out.Zones = Load(TEXT("DT_Zones"));
		Out.Beacons = Load(TEXT("DT_Beacons"));
		Out.Gates = Load(TEXT("DT_Gates"));
		Out.Puzzles = Load(TEXT("DT_Puzzles"));
		Out.Exits = Load(TEXT("DT_Exits"));
		Out.Signs = Load(TEXT("DT_Signs"));
		Out.EnemyGroups = Load(TEXT("DT_EnemyGroups"));
		return bAll;
	}

	bool BuildCatalog(const FCenizaWorldTables& Tables, Ceniza::FGameCatalog& Out, TArray<FString>* OutErrors)
	{
		Out = Ceniza::FGameCatalog();
		const UDataTable* const Needed[] = {Tables.Balance, Tables.Characters, Tables.Items, Tables.Shop, Tables.Chests, Tables.Npcs,
			Tables.Dialogues, Tables.Zones, Tables.Beacons, Tables.Gates, Tables.Puzzles, Tables.Exits, Tables.Signs, Tables.EnemyGroups};
		for (const UDataTable* Table : Needed)
		{
			if (!Table)
			{
				ReportWorldError(TEXT("A data table is missing."), OutErrors);
				return false;
			}
		}

		TArray<FString> Errors;
		ReadRules(*Tables.Balance, Out, &Errors);
		FCenizaHealthTuning Health;
		if (!CenizaBalance::LoadHealthTuning(Tables.Balance, Health, &Errors))
		{
			Errors.Add(TEXT("The health numbers are wrong."));
		}
		Out.Health = Health.Params;
		ReadEconomyTables(Tables, Out, &Errors);
		ReadStoryTables(Tables, Out, &Errors);
		ReadPlaceTables(Tables, Out, &Errors);

		TArray<FString> CatalogErrors;
		Ceniza::ValidateCatalog(Out, CatalogErrors);
		for (const FString& Error : CatalogErrors)
		{
			ReportWorldError(Error, &Errors);
		}
		if (OutErrors)
		{
			OutErrors->Append(Errors);
		}
		return Errors.IsEmpty();
	}

	bool LoadCatalog(Ceniza::FGameCatalog& Out, TArray<FString>* OutErrors)
	{
		FCenizaWorldTables Tables;
		return LoadTables(Tables, OutErrors) && BuildCatalog(Tables, Out, OutErrors);
	}
} // namespace CenizaWorldData
