#include "CenizaReach.h"

#include "CenizaEconomy.h"
#include "CenizaReachGrid.h"
#include "CenizaWorld.h"

namespace Ceniza
{
	namespace
	{
		/** Directions a Dash is tried in from a cell at the edge of a crack or of crystal. */
		constexpr int32 DashDirections = 32;
		/** Largest grid of a zone; a bigger one counts as open. */
		constexpr int32 MaxCells = 1 << 20;

		class FWalker
		{
		public:
			FWalker(const FGameCatalog& InCatalog, const FProgress& InProgress, FReach& InOut)
				: Catalog(InCatalog), Progress(InProgress), Out(InOut), bDash(InProgress.HasAbility(AbilityIds::Dash)),
				  bPulse(InProgress.HasAbility(AbilityIds::Pulse))
			{
			}

			void Run()
			{
				Grids.SetNum(Catalog.Zones.Num());
				for (int32 Index = 0; Index < Catalog.Zones.Num(); ++Index)
				{
					Build(Grids[Index], Catalog.Zones[Index]);
				}
				Arrive({Catalog.StartZone, Catalog.StartEntry});
				for (bool bWorked = true; bWorked;)
				{
					bWorked = false;
					for (FZoneGrid& Grid : Grids)
					{
						while (!Grid.Queue.IsEmpty())
						{
							bWorked = true;
							Step(Grid, Grid.Queue.Pop(EAllowShrinking::No));
						}
					}
				}
				CollectPuzzles();
			}

		private:
			void Build(FZoneGrid& Grid, const FZoneDef& Zone)
			{
				Grid.Zone = &Zone;
				BuildObstacles(Catalog, Zone.Id, Progress, Grid.Obstacles);
				if (!Zone.HasShape() || !IsUsableBox(Zone.Bounds))
				{
					return;
				}
				const double Radius = FMath::Max(Catalog.PlayerRadius, 0.0);
				Grid.Cell = FMath::Max(Radius, 20.0);
				Grid.Origin = Zone.Bounds.Min + FVector2D(Radius, Radius);
				const FVector2D Size = (Zone.Bounds.Max - Zone.Bounds.Min - FVector2D(2.0 * Radius, 2.0 * Radius)) / Grid.Cell;
				if (!(Size.X >= 0.0 && Size.Y >= 0.0 && (Size.X + 1.0) * (Size.Y + 1.0) <= MaxCells))
				{
					return;
				}
				Grid.Cols = FMath::FloorToInt32(Size.X) + 1;
				Grid.Rows = FMath::FloorToInt32(Size.Y) + 1;
				Grid.PaintAll();
				Grid.Visited.Init(false, Grid.Cols * Grid.Rows);
			}

			/** An arrival point is reached: walking starts from it too. */
			void Arrive(const FPlace& Place)
			{
				const int32 Index = Catalog.Zones.IndexOfByPredicate([&Place](const FZoneDef& Zone) { return Zone.Id == Place.Zone; });
				if (Index == INDEX_NONE || Out.Places.Contains(Place))
				{
					return;
				}
				const FZoneDef& Zone = Catalog.Zones[Index];
				const int32 Entry = Zone.Entries.IndexOfByKey(Place.Entry);
				if (Entry == INDEX_NONE)
				{
					return;
				}
				Out.Places.Add(Place);
				FZoneGrid& Grid = Grids[Index];
				if (!Grid.HasShape())
				{
					OpenZone(Zone);
				}
				else if (Zone.EntryPositions.IsValidIndex(Entry))
				{
					Grid.Seed(Zone.EntryPositions[Entry], 1);
				}
			}

			/** A zone without shape: all of it is in reach. */
			void OpenZone(const FZoneDef& Zone)
			{
				for (const FName Entry : Zone.Entries)
				{
					Arrive({Zone.Id, Entry});
				}
				for (const FExitDef& Exit : Catalog.Exits)
				{
					if (Exit.Zone == Zone.Id)
					{
						Arrive({Exit.ToZone, Exit.ToEntry});
					}
				}
				for (const FChestDef& Chest : Catalog.Chests)
				{
					if (Chest.Zone == Zone.Id)
					{
						Out.Chests.AddUnique(Chest.Id);
					}
				}
				for (const FShrineDef& Shrine : Catalog.Shrines)
				{
					if (Shrine.Zone == Zone.Id)
					{
						Out.Shrines.AddUnique(Shrine.Id);
					}
				}
				for (const FGateDef& Gate : Catalog.Gates)
				{
					if (Gate.Zone != Zone.Id || Progress.IsGateOpen(Gate.Id))
					{
						continue;
					}
					if (Gate.Kind == EGateKind::Key)
					{
						Out.KeyGates.AddUnique(Gate.Id);
					}
					else if (Gate.Kind == EGateKind::Shatter && bDash)
					{
						Out.Crystals.AddUnique(Gate.Id);
					}
				}
				for (const FBossRoomDef& Room : Catalog.BossRooms)
				{
					if (Room.Zone == Zone.Id)
					{
						Out.BossRooms.AddUnique(Room.Id);
					}
				}
				for (const FPuzzleDef& Puzzle : Catalog.Puzzles)
				{
					if (Puzzle.Zone == Zone.Id && (!Puzzle.NeedsPulse() || bPulse))
					{
						Out.Puzzles.AddUnique(Puzzle.Id);
					}
				}
			}

			void Step(FZoneGrid& Grid, int32 Index)
			{
				const FVector2D Point = Grid.Centre(Index);
				Look(Grid, Point);
				const int32 Col = Index % Grid.Cols;
				const int32 Row = Index / Grid.Cols;
				const int32 Around[] = {Col > 0 ? Index - 1 : INDEX_NONE, Col + 1 < Grid.Cols ? Index + 1 : INDEX_NONE,
					Row > 0 ? Index - Grid.Cols : INDEX_NONE, Row + 1 < Grid.Rows ? Index + Grid.Cols : INDEX_NONE};
				bool bAtEdge = false;
				for (const int32 Next : Around)
				{
					if (Next != INDEX_NONE)
					{
						bAtEdge |= Grid.Kind(Next) == ECell::Dashable;
						Grid.Visit(Next);
					}
				}
				if (bAtEdge && bDash)
				{
					TryDashes(Grid, Point);
				}
			}

			void TryDashes(FZoneGrid& Grid, const FVector2D& Point)
			{
				const FDashWorld World = Grid.Obstacles.DashWorld();
				// Crystal not yet noted is worth breaking even with nothing new behind it.
				const bool bCrystalNear = World.Barriers.ContainsByPredicate([this, &Point](const FDashBarrier& Barrier)
					{ return !Out.Crystals.Contains(Barrier.Id) && DistanceToBox(Point, Barrier.Area) <= Catalog.Dash.Distance; });
				for (int32 Turn = 0; Turn < DashDirections; ++Turn)
				{
					const double Angle = UE_DOUBLE_TWO_PI * Turn / DashDirections;
					const FVector2D Direction(FMath::Cos(Angle), FMath::Sin(Angle));
					if (!bCrystalNear && !HasNewGround(Grid, Point, Direction))
					{
						continue;
					}
					const FDashPlan Plan = PlanDash(Point, Direction, World, Catalog.Dash);
					if (!Plan.bStarts)
					{
						continue;
					}
					for (const FName Crystal : Plan.Broken)
					{
						Out.Crystals.AddUnique(Crystal);
					}
					// Where crystal stands, the far side opens once it is noted as broken.
					Grid.Seed(Plan.To, 0);
				}
			}

			/** True if a Dash that way might land on ground not walked yet: most of them cannot, and planning one costs more. */
			bool HasNewGround(FZoneGrid& Grid, const FVector2D& Point, const FVector2D& Direction) const
			{
				for (double Along = Grid.Cell; Along <= Catalog.Dash.Distance + Grid.Cell; Along += Grid.Cell)
				{
					const FVector2D Local = (Point + Direction * Along - Grid.Origin) / Grid.Cell;
					const int32 Col = FMath::RoundToInt32(Local.X);
					const int32 Row = FMath::RoundToInt32(Local.Y);
					if (Col >= 0 && Row >= 0 && Col < Grid.Cols && Row < Grid.Rows)
					{
						const int32 Index = Row * Grid.Cols + Col;
						if (!Grid.Visited[Index] && Grid.Kind(Index) == ECell::Free)
						{
							return true;
						}
					}
				}
				return false;
			}

			/** What can be used from a point the player stands on. */
			void Look(FZoneGrid& Grid, const FVector2D& Point)
			{
				const FName Zone = Grid.Zone->Id;
				const FInteractRules& Rules = Catalog.Interact;
				const double Radius = Grid.Obstacles.PlayerRadius;
				const auto InReach = [&Grid, &Point](const FVector2D& Thing, double Reach)
				{ return FVector2D::DistSquared(Point, Thing) <= Reach * Reach && !IsLineBlocked(Point, Thing, Grid.Obstacles.AllSolids); };

				for (int32 Entry = 0; Entry < Grid.Zone->EntryPositions.Num() && Entry < Grid.Zone->Entries.Num(); ++Entry)
				{
					if (FVector2D::Distance(Point, Grid.Zone->EntryPositions[Entry]) <= Grid.Cell * 1.5)
					{
						Arrive({Zone, Grid.Zone->Entries[Entry]});
					}
				}
				for (const FExitDef& Exit : Catalog.Exits)
				{
					if (Exit.Zone == Zone && CircleOverlapsBox(Point, Radius + 1.0, Exit.Area))
					{
						Arrive({Exit.ToZone, Exit.ToEntry});
					}
				}
				for (const FChestDef& Chest : Catalog.Chests)
				{
					if (Chest.Zone == Zone && Chest.bPlaced && InReach(Chest.Position, Rules.Reach + Rules.ExtraReach))
					{
						Out.Chests.AddUnique(Chest.Id);
					}
				}
				for (const FShrineDef& Shrine : Catalog.Shrines)
				{
					if (Shrine.Zone == Zone && InReach(Shrine.Position, Rules.Reach + Rules.AltarExtraReach))
					{
						Out.Shrines.AddUnique(Shrine.Id);
					}
				}
				for (const FGateDef& Gate : Catalog.Gates)
				{
					if (Gate.Zone == Zone && Gate.Kind == EGateKind::Key && !Progress.IsGateOpen(Gate.Id) && IsUsableBox(Gate.Area) &&
						DistanceToBox(Point, Gate.Area) <= Rules.Reach)
					{
						Out.KeyGates.AddUnique(Gate.Id);
					}
				}
				for (const FBossRoomDef& Room : Catalog.BossRooms)
				{
					if (Room.Zone == Zone && IsUsableBox(Room.Area) && Room.Area.IsInsideOrOn(Point))
					{
						Out.BossRooms.AddUnique(Room.Id);
					}
				}
				for (const FPuzzleDef& Puzzle : Catalog.Puzzles)
				{
					if (Puzzle.Zone != Zone)
					{
						continue;
					}
					if (Puzzle.Kind == EPuzzleKind::Blocks)
					{
						// Each block must be walked up to.
						for (int32 Block = 0; Block < Puzzle.Blocks.Num(); ++Block)
						{
							if (FVector2D::Distance(Point, CellCenter(Puzzle, Puzzle.Blocks[Block])) <= Puzzle.CellSize * 1.5)
							{
								Pieces.AddUnique(TPair<FName, int32>(Puzzle.Id, Block));
							}
						}
						continue;
					}
					const bool bByPulse = Puzzle.NeedsPulse();
					if (bByPulse && !bPulse)
					{
						continue;
					}
					const double Reach = bByPulse ? Catalog.Pulse.Range : Rules.Reach + Rules.ExtraReach;
					for (int32 Switch = 0; Switch < Puzzle.SwitchPositions.Num(); ++Switch)
					{
						const TPair<FName, int32> Piece(Puzzle.Id, Switch);
						if (!Pieces.Contains(Piece) && InReach(Puzzle.SwitchPositions[Switch], Reach))
						{
							Pieces.Add(Piece);
						}
					}
				}
			}

			void CollectPuzzles()
			{
				for (const FPuzzleDef& Puzzle : Catalog.Puzzles)
				{
					const int32 Needed = Puzzle.Kind == EPuzzleKind::Blocks ? Puzzle.Blocks.Num() : Puzzle.Switches.Num();
					int32 Found = 0;
					for (const TPair<FName, int32>& Piece : Pieces)
					{
						Found += Piece.Key == Puzzle.Id ? 1 : 0;
					}
					if (Needed > 0 && Found >= Needed)
					{
						Out.Puzzles.AddUnique(Puzzle.Id);
					}
				}
			}

			const FGameCatalog& Catalog;
			const FProgress& Progress;
			FReach& Out;
			const bool bDash;
			const bool bPulse;
			TArray<FZoneGrid> Grids;
			/** Pieces of puzzles seen: blocks or switches, by index. */
			TArray<TPair<FName, int32>> Pieces;
		};
	} // namespace

	void FindReach(const FGameCatalog& Catalog, const FProgress& Progress, FReach& Out)
	{
		Out = FReach();
		FWalker(Catalog, Progress, Out).Run();
	}

	bool AdvancePlaythrough(FProgress& Progress, const FGameCatalog& Catalog)
	{
		TArray<FName> Opened;
		bool bChanged = SetStoryFlag(Progress, Catalog, StoryFlags::BladeTaken, Opened);
		FReach Reach;
		FindReach(Catalog, Progress, Reach);
		for (const FName Chest : Reach.Chests)
		{
			bChanged |= !Progress.IsChestOpen(Chest) && OpenChest(Progress, Catalog, Chest).Status == EChestStatus::Opened;
		}
		for (const FName Puzzle : Reach.Puzzles)
		{
			bChanged |= SolvePuzzle(Progress, Catalog, Puzzle, Opened);
		}
		for (const FName Id : Reach.Shrines)
		{
			const FShrineDef* Shrine = Catalog.FindShrine(Id);
			bChanged |= Shrine && LearnAbility(Progress, Catalog, Shrine->Ability, Opened);
		}
		for (const FName Gate : Reach.KeyGates)
		{
			bChanged |= UseGate(Progress, Catalog, Gate) == EGateUse::Opened;
		}
		const int32 Gates = Progress.Gates.Num();
		ShatterGates(Progress, Catalog, Reach.Crystals, Opened);
		bChanged |= Progress.Gates.Num() != Gates;
		if (Progress.HasAbility(AbilityIds::Dash))
		{
			for (const FName Boss : Reach.BossRooms)
			{
				bChanged |= DefeatBoss(Progress, Catalog, Boss, Opened);
			}
		}
		return bChanged;
	}
} // namespace Ceniza
