#include "CenizaWorldDataReader.h"

#include "CenizaCatalog.h"
#include "CenizaGeometry.h"
#include "CenizaWorldData.h"
#include "CenizaZoneRows.h"

namespace CenizaWorldData
{
	namespace
	{
		template<typename TDef>
		TDef* FindDef(TArray<TDef>& Defs, FName Id)
		{
			return Defs.FindByPredicate([Id](const TDef& Def) { return Def.Id == Id; });
		}

		bool IsFiniteRow(const FCenizaZoneShapeRow& Row)
		{
			return FMath::IsFinite(Row.X) && FMath::IsFinite(Row.Y) && FMath::IsFinite(Row.HalfX) && FMath::IsFinite(Row.HalfY) &&
				   FMath::IsFinite(Row.Height);
		}

		bool ParsePiece(FName Text, Ceniza::EPuzzlePiece& Out)
		{
			if (Text == TEXT("stone"))
			{
				Out = Ceniza::EPuzzlePiece::Stone;
			}
			else if (Text == TEXT("torch"))
			{
				Out = Ceniza::EPuzzlePiece::Torch;
			}
			else if (Text == TEXT("prism"))
			{
				Out = Ceniza::EPuzzlePiece::Prism;
			}
			else
			{
				return false;
			}
			return true;
		}

		/** Places a switch of a sequence puzzle of the zone; every puzzle keeps its places in the order of its switches. */
		bool PlaceSwitch(Ceniza::FGameCatalog& Out, const FCenizaZoneShapeRow& Row, Ceniza::EPuzzlePiece Piece, TSet<FName>& Placed)
		{
			for (Ceniza::FPuzzleDef& Puzzle : Out.Puzzles)
			{
				const int32 Index = Puzzle.Switches.IndexOfByKey(Row.Ref);
				if (Puzzle.Zone != Row.Zone || Index == INDEX_NONE)
				{
					continue;
				}
				bool bAgain = false;
				Placed.Add(Row.Ref, &bAgain);
				// All the switches of a puzzle are of one kind.
				const bool bMixed = !Puzzle.SwitchPositions.IsEmpty() && Puzzle.Piece != Piece;
				if (bAgain || bMixed)
				{
					return false;
				}
				Puzzle.Piece = Piece;
				if (Puzzle.SwitchPositions.Num() < Puzzle.Switches.Num())
				{
					Puzzle.SwitchPositions.SetNumZeroed(Puzzle.Switches.Num());
				}
				Puzzle.SwitchPositions[Index] = FVector2D(Row.X, Row.Y);
				return true;
			}
			return false;
		}

		bool ApplyShape(Ceniza::FGameCatalog& Out, const FCenizaZoneShapeRow& Row, TSet<FName>& Entries, TSet<FName>& Switches)
		{
			Ceniza::FZoneDef* Zone = FindDef(Out.Zones, Row.Zone);
			if (!Zone || !IsFiniteRow(Row))
			{
				return false;
			}
			const FVector2D Point(Row.X, Row.Y);
			const bool bBox = Row.HalfX > 0.0f && Row.HalfY > 0.0f;
			const FBox2D Box = bBox ? Ceniza::MakeBox(Point, Row.HalfX, Row.HalfY) : FBox2D(ForceInit);
			if (Row.Kind == TEXT("bounds"))
			{
				Zone->Bounds = Box;
				Zone->CeilingHeight = Row.Height;
				return bBox;
			}
			if (Row.Kind == TEXT("wall") || Row.Kind == TEXT("crack"))
			{
				if (bBox)
				{
					(Row.Kind == TEXT("wall") ? Zone->Walls : Zone->Cracks).Add(Box);
				}
				return bBox;
			}
			if (Row.Kind == TEXT("gate"))
			{
				Ceniza::FGateDef* Gate = FindDef(Out.Gates, Row.Ref);
				if (Gate && Gate->Zone == Row.Zone)
				{
					Gate->Area = Box;
					return bBox;
				}
				return false;
			}
			if (Row.Kind == TEXT("exit"))
			{
				Ceniza::FExitDef* Exit = FindDef(Out.Exits, Row.Ref);
				if (Exit && Exit->Zone == Row.Zone)
				{
					Exit->Area = Box;
					return bBox;
				}
				return false;
			}
			if (Row.Kind == TEXT("chest"))
			{
				Ceniza::FChestDef* Chest = FindDef(Out.Chests, Row.Ref);
				if (Chest && Chest->Zone == Row.Zone && !Chest->bPlaced)
				{
					Chest->Position = Point;
					Chest->bPlaced = true;
					return true;
				}
				return false;
			}
			if (Row.Kind == TEXT("entry"))
			{
				const int32 Index = Zone->Entries.IndexOfByKey(Row.Ref);
				bool bAgain = false;
				Entries.Add(FName(*(Row.Zone.ToString() + TEXT("/") + Row.Ref.ToString())), &bAgain);
				if (Index == INDEX_NONE || bAgain)
				{
					return false;
				}
				if (Zone->EntryPositions.Num() < Zone->Entries.Num())
				{
					Zone->EntryPositions.SetNumZeroed(Zone->Entries.Num());
				}
				Zone->EntryPositions[Index] = Point;
				return true;
			}
			Ceniza::EPuzzlePiece Piece;
			return ParsePiece(Row.Kind, Piece) && PlaceSwitch(Out, Row, Piece, Switches);
		}

		/** A place left without its row would sit at the middle of the zone without a word: say it. */
		void CheckAllPlaced(
			const Ceniza::FGameCatalog& Out, const TSet<FName>& Entries, const TSet<FName>& Switches, TArray<FString>* OutErrors)
		{
			for (const Ceniza::FZoneDef& Zone : Out.Zones)
			{
				if (!Zone.HasShape())
				{
					continue;
				}
				for (const FName Entry : Zone.Entries)
				{
					if (!Entries.Contains(FName(*(Zone.Id.ToString() + TEXT("/") + Entry.ToString()))))
					{
						ReportWorldError(
							FString::Printf(TEXT("Entry %s of %s has no place."), *Entry.ToString(), *Zone.Id.ToString()), OutErrors);
					}
				}
				for (const Ceniza::FPuzzleDef& Puzzle : Out.Puzzles)
				{
					if (Puzzle.Zone != Zone.Id)
					{
						continue;
					}
					for (const FName Switch : Puzzle.Switches)
					{
						if (!Switches.Contains(Switch))
						{
							ReportWorldError(FString::Printf(TEXT("Switch %s has no place."), *Switch.ToString()), OutErrors);
						}
					}
				}
			}
		}

		bool ParsePattern(const FString& Text, TArray<Ceniza::EGuardianAttack>& Out)
		{
			TArray<FString> Parts;
			Text.ParseIntoArray(Parts, TEXT(";"), true);
			for (const FString& Part : Parts)
			{
				Ceniza::EGuardianAttack Attack;
				if (!Ceniza::ParseGuardianAttack(Part, Attack))
				{
					return false;
				}
				Out.Add(Attack);
			}
			return true;
		}

		bool ConvertGuardian(const FCenizaGuardianRow& Row, Ceniza::FGuardianParams& Out)
		{
			Out.MaxHealth = Row.MaxHealth;
			Out.Radius = Row.Radius;
			Out.Speed = Row.Speed;
			Out.Awaken = Row.Awaken;
			Out.Stalk = Row.Stalk;
			Out.Stage2Stalk = Row.Stage2Stalk;
			Out.StalkMaxFactor = Row.StalkMaxFactor;
			Out.StalkTurnRate = Row.StalkTurnRate;
			Out.WindupTurnRate = Row.WindupTurnRate;
			Out.WindupTrackShare = Row.WindupTrackShare;
			Out.SweepApproach = Row.SweepApproach;
			Out.RangedApproach = Row.RangedApproach;
			Out.FarDistance = Row.FarDistance;
			Out.FarSpeed = Row.FarSpeed;
			Out.FarStalk = Row.FarStalk;
			Out.FarSpikesLead = Row.FarSpikesLead;
			Out.SecondStageAt = Row.SecondStageAt;
			Out.Shielding = Row.Shielding;
			Out.Stagger = Row.Stagger;
			Out.StaggerDamageFactor = Row.StaggerDamageFactor;
			Out.ArmorDownTime = Row.ArmorDownTime;
			Out.Dissolve = Row.Dissolve;
			Out.DashHitMargin = Row.DashHitMargin;
			Out.LeaveMargin = Row.LeaveMargin;
			Out.SparksMin = Row.SparksMin;
			Out.SparksMax = Row.SparksMax;

			Out.Sweep.Windup = Row.SweepWindup;
			Out.Sweep.Active = Row.SweepActive;
			Out.Sweep.Recover = Row.SweepRecover;
			Out.Sweep.Damage = Row.SweepDamage;
			Out.Sweep.Reach = Row.SweepReach;
			Out.Sweep.HalfArc = Row.SweepHalfArc;
			Out.Spikes.Windup = Row.SpikesWindup;
			Out.Spikes.Active = Row.SpikesActive;
			Out.Spikes.Recover = Row.SpikesRecover;
			Out.Spikes.Damage = Row.SpikesDamage;
			Out.Spikes.Radius = Row.SpikesRadius;
			Out.Spikes.Count = Row.SpikesCount;
			Out.Spikes.Spread = Row.SpikesSpread;
			Out.Spikes.EdgeMargin = Row.SpikesEdgeMargin;
			Out.Shards.Windup = Row.ShardsWindup;
			Out.Shards.Active = Row.ShardsActive;
			Out.Shards.Recover = Row.ShardsRecover;
			Out.Shards.Damage = Row.ShardsDamage;
			Out.Shards.Count = Row.ShardsCount;
			Out.Shards.Arc = Row.ShardsArc;
			Out.Shards.Speed = Row.ShardsSpeed;
			Out.Shards.Radius = Row.ShardsRadius;
			Out.Shards.Lifetime = Row.ShardsLifetime;
			return ParsePattern(Row.Stage1, Out.Stage1) && ParsePattern(Row.Stage2, Out.Stage2) && ParsePattern(Row.Far, Out.Far);
		}
	} // namespace

	void ReadZoneTables(const FCenizaWorldTables& Tables, Ceniza::FGameCatalog& Out, TArray<FString>* OutErrors)
	{
		if (Tables.Shrines)
		{
			ForEachWorldRow<FCenizaShrineRow>(*Tables.Shrines, OutErrors,
				[&Out](FName Id, const FCenizaShrineRow& Row)
				{
					Out.Shrines.Add({Id, Row.Zone, Row.Ability, FVector2D(Row.X, Row.Y)});
					return true;
				});
		}
		if (Tables.BossRooms)
		{
			ForEachWorldRow<FCenizaBossRoomRow>(*Tables.BossRooms, OutErrors,
				[&Out](FName Id, const FCenizaBossRoomRow& Row)
				{
					// Not the FBox2D constructor: it would put a swapped minimum and maximum right without a word.
					FBox2D Area(ForceInit);
					Area.Min = FVector2D(Row.MinX, Row.MinY);
					Area.Max = FVector2D(Row.MaxX, Row.MaxY);
					Area.bIsValid = true;
					Out.BossRooms.Add({Id, Row.Zone, FVector2D(Row.X, Row.Y), FMath::DegreesToRadians(double(Row.YawDegrees)), Area});
					return true;
				});
		}
		if (Tables.Guardian)
		{
			ForEachWorldRow<FCenizaGuardianRow>(*Tables.Guardian, OutErrors,
				[&Out](FName Id, const FCenizaGuardianRow& Row)
				{
					if (Id != Ceniza::BossIds::Guardian || !ConvertGuardian(Row, Out.Guardian))
					{
						return false;
					}
					Out.bHasGuardian = true;
					return true;
				});
		}
		if (Tables.ZoneShapes)
		{
			TSet<FName> Entries;
			TSet<FName> Switches;
			ForEachWorldRow<FCenizaZoneShapeRow>(*Tables.ZoneShapes, OutErrors,
				[&Out, &Entries, &Switches](FName, const FCenizaZoneShapeRow& Row) { return ApplyShape(Out, Row, Entries, Switches); });
			CheckAllPlaced(Out, Entries, Switches, OutErrors);
		}
	}
} // namespace CenizaWorldData
