#include "CenizaPuzzle.h"

namespace Ceniza
{
	namespace
	{
		/** Most arrangements the solver looks at before giving up. */
		constexpr int32 MaxSolverStates = 200000;

		const FIntPoint PushSteps[] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};

		bool IsInsideGrid(const FPuzzleDef& Puzzle, FIntPoint Cell)
		{
			return Cell.X >= 0 && Cell.Y >= 0 && Cell.X < Puzzle.Cols && Cell.Y < Puzzle.Rows;
		}

		FString ArrangementKey(TConstArrayView<FIntPoint> Blocks)
		{
			FString Key;
			for (const FIntPoint& Block : Blocks)
			{
				Key += FString::Printf(TEXT("%d,%d;"), Block.X, Block.Y);
			}
			return Key;
		}
	} // namespace

	FVector2D CellCenter(const FPuzzleDef& Puzzle, FIntPoint Cell)
	{
		return FVector2D(Puzzle.Origin.X + Cell.Y * Puzzle.CellSize, Puzzle.Origin.Y + Cell.X * Puzzle.CellSize);
	}

	bool IsCellFree(const FPuzzleDef& Puzzle, TConstArrayView<FIntPoint> Blocks, FIntPoint Cell)
	{
		return IsInsideGrid(Puzzle, Cell) && !Puzzle.Solids.Contains(Cell) && !Blocks.Contains(Cell);
	}

	bool ArePlatesCovered(const FPuzzleDef& Puzzle, TConstArrayView<FIntPoint> Blocks)
	{
		if (Puzzle.Plates.IsEmpty())
		{
			return false;
		}
		for (const FIntPoint& Plate : Puzzle.Plates)
		{
			if (!Blocks.Contains(Plate))
			{
				return false;
			}
		}
		return true;
	}

	FIntPoint PushDirection(const FVector2D& Player, const FVector2D& Block)
	{
		const FVector2D Delta = Block - Player;
		if (FMath::Abs(Delta.Y) >= FMath::Abs(Delta.X))
		{
			return FIntPoint(Delta.Y < 0.0 ? -1 : 1, 0);
		}
		return FIntPoint(0, Delta.X < 0.0 ? -1 : 1);
	}

	int32 ShortestSolution(const FPuzzleDef& Puzzle)
	{
		if (Puzzle.Kind != EPuzzleKind::Blocks)
		{
			return INDEX_NONE;
		}
		TSet<FString> Seen;
		Seen.Add(ArrangementKey(Puzzle.Blocks));
		TArray<TArray<FIntPoint>> Frontier;
		Frontier.Add(Puzzle.Blocks);
		for (int32 Pushes = 0; !Frontier.IsEmpty(); ++Pushes)
		{
			TArray<TArray<FIntPoint>> Next;
			for (const TArray<FIntPoint>& Blocks : Frontier)
			{
				if (ArePlatesCovered(Puzzle, Blocks))
				{
					return Pushes;
				}
				for (int32 Index = 0; Index < Blocks.Num(); ++Index)
				{
					for (const FIntPoint& Step : PushSteps)
					{
						const FIntPoint Target = Blocks[Index] + Step;
						const FIntPoint Behind = Blocks[Index] - Step;
						// Outside the grid there is free floor; inside, the player cannot stand in a rock or a block.
						const bool bCanStand = !IsInsideGrid(Puzzle, Behind) || IsCellFree(Puzzle, Blocks, Behind);
						if (!bCanStand || !IsCellFree(Puzzle, Blocks, Target))
						{
							continue;
						}
						TArray<FIntPoint> Moved = Blocks;
						Moved[Index] = Target;
						bool bAlreadySeen = false;
						Seen.Add(ArrangementKey(Moved), &bAlreadySeen);
						if (!bAlreadySeen)
						{
							Next.Add(MoveTemp(Moved));
						}
					}
				}
			}
			if (Seen.Num() > MaxSolverStates)
			{
				break;
			}
			Frontier = MoveTemp(Next);
		}
		return INDEX_NONE;
	}

	void FPuzzleState::Enter(const FPuzzleDef& Puzzle, bool bInSolved)
	{
		bSolved = bInSolved;
		Pressed = bSolved ? Puzzle.Order.Num() : 0;
		Blocks = bSolved ? Puzzle.Plates : Puzzle.Blocks;
	}

	ESwitchResult FPuzzleState::PressSwitch(const FPuzzleDef& Puzzle, FName SwitchId)
	{
		if (bSolved || Puzzle.Kind != EPuzzleKind::Sequence || !Puzzle.Order.IsValidIndex(Pressed) || !Puzzle.Switches.Contains(SwitchId))
		{
			return ESwitchResult::Ignored;
		}
		if (Puzzle.Order[Pressed] != SwitchId)
		{
			// The one just used may be the first of a new try.
			Pressed = Puzzle.Order[0] == SwitchId ? 1 : 0;
			return ESwitchResult::Wrong;
		}
		if (++Pressed >= Puzzle.Order.Num())
		{
			bSolved = true;
			return ESwitchResult::Solved;
		}
		return ESwitchResult::Advance;
	}

	EPushResult FPuzzleState::PushBlock(const FPuzzleDef& Puzzle, int32 BlockIndex, FIntPoint Direction)
	{
		if (bSolved || !Blocks.IsValidIndex(BlockIndex) || FMath::Abs(Direction.X) + FMath::Abs(Direction.Y) != 1)
		{
			return EPushResult::Ignored;
		}
		const FIntPoint Target = Blocks[BlockIndex] + Direction;
		if (!IsCellFree(Puzzle, Blocks, Target))
		{
			return EPushResult::Blocked;
		}
		Blocks[BlockIndex] = Target;
		if (ArePlatesCovered(Puzzle, Blocks))
		{
			bSolved = true;
			return EPushResult::Solved;
		}
		return EPushResult::Moved;
	}

	bool FPuzzleState::Reset(const FPuzzleDef& Puzzle)
	{
		if (bSolved)
		{
			return false;
		}
		Enter(Puzzle, false);
		return true;
	}
} // namespace Ceniza
