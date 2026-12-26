#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** Kinds of puzzle of Data/Puzzles.json. There is never a time limit and the hint is always in sight. */
	enum class EPuzzleKind : uint8
	{
		/** Push blocks over plates on a grid. */
		Blocks,
		/** Use switches in the right order. */
		Sequence,
	};

	/** What the switches of a sequence are: a stone is used by hand, a torch or a prism only lights with the Pulse. */
	enum class EPuzzlePiece : uint8
	{
		Stone,
		Torch,
		Prism,
	};

	/** One puzzle. A cell is (X = column, Y = row) of the grid. */
	struct FPuzzleDef
	{
		FName Id;
		FName Zone;
		/** Sign (or mural) that shows the clue. */
		FName HintSign;
		EPuzzleKind Kind = EPuzzleKind::Blocks;

		/** Blocks: centre of the cell (0, 0) on the ground plane, size of a cell, grid and what is on it. */
		FVector2D Origin = FVector2D::ZeroVector;
		double CellSize = 0.0;
		int32 Cols = 0;
		int32 Rows = 0;
		TArray<FIntPoint> Solids;
		TArray<FIntPoint> Blocks;
		TArray<FIntPoint> Plates;

		/** Sequence: the switches there are and the order that solves it. */
		TArray<FName> Switches;
		TArray<FName> Order;
		/** Symbol drawn on each switch, in the order of Switches (Sol, Luna, Estrella). */
		TArray<FName> Symbols;
		EPuzzlePiece Piece = EPuzzlePiece::Stone;
		/** Where each switch stands, in the order of Switches; empty if unknown. */
		TArray<FVector2D> SwitchPositions;

		bool NeedsPulse() const { return Kind == EPuzzleKind::Sequence && Piece != EPuzzlePiece::Stone; }
	};

	enum class ESwitchResult : uint8
	{
		/** Solved already or not a switch of this puzzle. */
		Ignored,
		Advance,
		/** Not the one that came next: the order starts again. */
		Wrong,
		Solved,
	};

	enum class EPushResult : uint8
	{
		/** Solved already, no such block or not one step in a straight line. */
		Ignored,
		/** The cell beyond is outside the grid or taken. */
		Blocked,
		Moved,
		Solved,
	};

	/** Centre of a cell on the ground plane: the row goes along X, the column along Y. */
	CENIZALOGIC_API FVector2D CellCenter(const FPuzzleDef& Puzzle, FIntPoint Cell);

	/** True if a block can be in that cell: inside the grid, no rock and no other block. */
	CENIZALOGIC_API bool IsCellFree(const FPuzzleDef& Puzzle, TConstArrayView<FIntPoint> Blocks, FIntPoint Cell);

	/** True if every plate has a block on it (false without plates). */
	CENIZALOGIC_API bool ArePlatesCovered(const FPuzzleDef& Puzzle, TConstArrayView<FIntPoint> Blocks);

	/** Direction of a push, one cell from the player towards the block along the longer axis. */
	CENIZALOGIC_API FIntPoint PushDirection(const FVector2D& Player, const FVector2D& Block);

	/**
	 * Fewest pushes that solve a block puzzle, with the player able to stand behind the block each time. INDEX_NONE
	 * if it has no solution (or it is too big to search). Allocates: for the data checks, not for the game.
	 */
	CENIZALOGIC_API int32 ShortestSolution(const FPuzzleDef& Puzzle);

	/** The state of one puzzle in the zone the player is in. Only "solved" is saved; the rest starts again. */
	class CENIZALOGIC_API FPuzzleState
	{
	public:
		/** On entering the zone. A solved puzzle keeps its blocks on the plates. */
		void Enter(const FPuzzleDef& Puzzle, bool bInSolved);

		ESwitchResult PressSwitch(const FPuzzleDef& Puzzle, FName SwitchId);

		/** Pushes a block one cell. Direction is (±1, 0) or (0, ±1) in (column, row). */
		EPushResult PushBlock(const FPuzzleDef& Puzzle, int32 BlockIndex, FIntPoint Direction);

		/** The reset button: blocks back to their places. False (nothing changes) once solved. */
		bool Reset(const FPuzzleDef& Puzzle);

		bool IsSolved() const { return bSolved; }

		/** Switches already right in a row. */
		int32 GetPressed() const { return Pressed; }

		const TArray<FIntPoint>& GetBlocks() const { return Blocks; }

	private:
		TArray<FIntPoint> Blocks;
		int32 Pressed = 0;
		bool bSolved = false;
	};
} // namespace Ceniza
