#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaWorldTest;

namespace
{
	const FIntPoint PuzzleRight(1, 0);
	const FIntPoint PuzzleLeft(-1, 0);
	const FIntPoint PuzzleDown(0, 1);
	const FIntPoint PuzzleUp(0, -1);
} // namespace

CENIZA_WORLD_TEST(FPuzzleCellCenterTest, "CenizaYLuz.Logic.Puzzle.CellCentres")
{
	const FPuzzleDef Puzzle = BlockPuzzle();
	TestEqual(TEXT("Origin cell"), CellCenter(Puzzle, FIntPoint(0, 0)), FVector2D(-600.0, 700.0));
	TestEqual(TEXT("Column along Y, row along X"), CellCenter(Puzzle, FIntPoint(2, 1)), FVector2D(-400.0, 1100.0));
	return true;
}

CENIZA_WORLD_TEST(FPuzzlePushDirectionTest, "CenizaYLuz.Logic.Puzzle.PushGoesAwayFromThePlayer")
{
	const FVector2D Block(0.0, 0.0);
	TestEqual(TEXT("From behind in Y"), PushDirection(FVector2D(10.0, -200.0), Block), PuzzleRight);
	TestEqual(TEXT("From the other side"), PushDirection(FVector2D(10.0, 200.0), Block), PuzzleLeft);
	TestEqual(TEXT("From behind in X"), PushDirection(FVector2D(-200.0, 10.0), Block), PuzzleDown);
	TestEqual(TEXT("From ahead in X"), PushDirection(FVector2D(200.0, 10.0), Block), PuzzleUp);
	return true;
}

CENIZA_WORLD_TEST(FPuzzlePushTest, "CenizaYLuz.Logic.Puzzle.PushMovesOneCell")
{
	const FPuzzleDef Puzzle = BlockPuzzle();
	FPuzzleState State;
	State.Enter(Puzzle, false);
	TestTrue(TEXT("Moved"), State.PushBlock(Puzzle, 0, PuzzleRight) == EPushResult::Moved);
	TestEqual(TEXT("One column over"), State.GetBlocks()[0], FIntPoint(3, 1));
	return true;
}

CENIZA_WORLD_TEST(FPuzzleBlockedTest, "CenizaYLuz.Logic.Puzzle.RocksAndEdgesStopTheBlock")
{
	const FPuzzleDef Puzzle = BlockPuzzle();
	FPuzzleState State;
	State.Enter(Puzzle, false);
	State.PushBlock(Puzzle, 0, PuzzleRight);
	TestTrue(TEXT("The rock below"), State.PushBlock(Puzzle, 0, PuzzleDown) == EPushResult::Blocked);
	State.PushBlock(Puzzle, 0, PuzzleUp);
	TestTrue(TEXT("The edge of the grid"), State.PushBlock(Puzzle, 0, PuzzleUp) == EPushResult::Blocked);
	TestEqual(TEXT("Stayed"), State.GetBlocks()[0], FIntPoint(3, 0));
	return true;
}

CENIZA_WORLD_TEST(FPuzzleBadPushTest, "CenizaYLuz.Logic.Puzzle.BadPushesAreIgnored")
{
	const FPuzzleDef Puzzle = BlockPuzzle();
	FPuzzleState State;
	State.Enter(Puzzle, false);
	TestTrue(TEXT("No such block"), State.PushBlock(Puzzle, 3, PuzzleRight) == EPushResult::Ignored);
	TestTrue(TEXT("Diagonal"), State.PushBlock(Puzzle, 0, FIntPoint(1, 1)) == EPushResult::Ignored);
	TestTrue(TEXT("Two cells"), State.PushBlock(Puzzle, 0, FIntPoint(2, 0)) == EPushResult::Ignored);
	TestTrue(TEXT("Nowhere"), State.PushBlock(Puzzle, 0, FIntPoint(0, 0)) == EPushResult::Ignored);
	TestEqual(TEXT("Untouched"), State.GetBlocks()[0], FIntPoint(2, 1));
	return true;
}

CENIZA_WORLD_TEST(FPuzzleTwoBlocksTest, "CenizaYLuz.Logic.Puzzle.BlocksDoNotOverlap")
{
	FPuzzleDef Puzzle = BlockPuzzle();
	Puzzle.Blocks = {FIntPoint(0, 0), FIntPoint(1, 0)};
	FPuzzleState State;
	State.Enter(Puzzle, false);
	TestTrue(TEXT("The other block is in the way"), State.PushBlock(Puzzle, 0, PuzzleRight) == EPushResult::Blocked);
	return true;
}

CENIZA_WORLD_TEST(FPuzzleSolveTest, "CenizaYLuz.Logic.Puzzle.CoveringThePlateSolvesIt")
{
	const FPuzzleDef Puzzle = BlockPuzzle();
	FPuzzleState State;
	State.Enter(Puzzle, false);
	const FIntPoint Path[] = {PuzzleRight, PuzzleRight, PuzzleDown, PuzzleDown};
	for (const FIntPoint& Step : Path)
	{
		TestTrue(TEXT("Moves"), State.PushBlock(Puzzle, 0, Step) == EPushResult::Moved);
	}
	TestTrue(TEXT("The last push solves"), State.PushBlock(Puzzle, 0, PuzzleDown) == EPushResult::Solved);
	TestTrue(TEXT("Solved"), State.IsSolved());
	TestTrue(TEXT("Blocks no longer move"), State.PushBlock(Puzzle, 0, PuzzleLeft) == EPushResult::Ignored);
	TestFalse(TEXT("Nor reset"), State.Reset(Puzzle));
	return true;
}

CENIZA_WORLD_TEST(FPuzzleResetTest, "CenizaYLuz.Logic.Puzzle.ResetPutsBlocksBack")
{
	const FPuzzleDef Puzzle = BlockPuzzle();
	FPuzzleState State;
	State.Enter(Puzzle, false);
	State.PushBlock(Puzzle, 0, PuzzleRight);
	TestTrue(TEXT("Reset"), State.Reset(Puzzle));
	TestEqual(TEXT("Home"), State.GetBlocks()[0], FIntPoint(2, 1));
	return true;
}

CENIZA_WORLD_TEST(FPuzzleReenterTest, "CenizaYLuz.Logic.Puzzle.OnlySolvedIsKeptBetweenVisits")
{
	const FPuzzleDef Puzzle = BlockPuzzle();
	FPuzzleState State;
	State.Enter(Puzzle, false);
	State.PushBlock(Puzzle, 0, PuzzleRight);
	State.Enter(Puzzle, false);
	TestEqual(TEXT("Half done starts again"), State.GetBlocks()[0], FIntPoint(2, 1));
	State.Enter(Puzzle, true);
	TestEqual(TEXT("Solved keeps the block on the plate"), State.GetBlocks()[0], FIntPoint(4, 4));
	TestTrue(TEXT("Solved"), State.IsSolved());
	return true;
}

CENIZA_WORLD_TEST(FPuzzleSequenceTest, "CenizaYLuz.Logic.Puzzle.RightOrderSolves")
{
	const FPuzzleDef Puzzle = SequencePuzzle();
	FPuzzleState State;
	State.Enter(Puzzle, false);
	TestTrue(TEXT("Sun"), State.PressSwitch(Puzzle, TEXT("Sun")) == ESwitchResult::Advance);
	TestTrue(TEXT("Star"), State.PressSwitch(Puzzle, TEXT("Star")) == ESwitchResult::Advance);
	TestEqual(TEXT("Two in a row"), State.GetPressed(), 2);
	TestTrue(TEXT("Moon"), State.PressSwitch(Puzzle, TEXT("Moon")) == ESwitchResult::Solved);
	TestTrue(TEXT("Nothing after"), State.PressSwitch(Puzzle, TEXT("Sun")) == ESwitchResult::Ignored);
	return true;
}

CENIZA_WORLD_TEST(FPuzzleWrongTest, "CenizaYLuz.Logic.Puzzle.AMistakeStartsAgain")
{
	const FPuzzleDef Puzzle = SequencePuzzle();
	FPuzzleState State;
	State.Enter(Puzzle, false);
	State.PressSwitch(Puzzle, TEXT("Sun"));
	TestTrue(TEXT("Wrong"), State.PressSwitch(Puzzle, TEXT("Moon")) == ESwitchResult::Wrong);
	TestEqual(TEXT("From zero"), State.GetPressed(), 0);
	State.PressSwitch(Puzzle, TEXT("Sun"));
	TestTrue(TEXT("The first one again is wrong"), State.PressSwitch(Puzzle, TEXT("Sun")) == ESwitchResult::Wrong);
	TestEqual(TEXT("But counts as the new first"), State.GetPressed(), 1);
	return true;
}

CENIZA_WORLD_TEST(FPuzzleForeignSwitchTest, "CenizaYLuz.Logic.Puzzle.ForeignSwitchIsIgnored")
{
	const FPuzzleDef Puzzle = SequencePuzzle();
	FPuzzleState State;
	State.Enter(Puzzle, false);
	State.PressSwitch(Puzzle, TEXT("Sun"));
	TestTrue(TEXT("Ignored"), State.PressSwitch(Puzzle, TEXT("Comet")) == ESwitchResult::Ignored);
	TestEqual(TEXT("Progress kept"), State.GetPressed(), 1);
	State.Enter(Puzzle, false);
	TestEqual(TEXT("Leaving starts again"), State.GetPressed(), 0);
	return true;
}

CENIZA_WORLD_TEST(FPuzzleSolverTest, "CenizaYLuz.Logic.Puzzle.SolverFindsTheShortestWay")
{
	TestEqual(TEXT("Two right, three down"), ShortestSolution(BlockPuzzle()), 5);
	FPuzzleDef Walled = BlockPuzzle();
	Walled.Blocks = {FIntPoint(0, 0)};
	Walled.Solids = {FIntPoint(1, 0), FIntPoint(0, 1)};
	TestEqual(TEXT("A walled in block never leaves"), ShortestSolution(Walled), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("A sequence is not a grid"), ShortestSolution(SequencePuzzle()), static_cast<int32>(INDEX_NONE));
	return true;
}

CENIZA_WORLD_TEST(FPuzzleNoPlatesTest, "CenizaYLuz.Logic.Puzzle.WithoutPlatesNothingIsSolved")
{
	FPuzzleDef Puzzle = BlockPuzzle();
	Puzzle.Plates.Empty();
	TestFalse(TEXT("Not covered"), ArePlatesCovered(Puzzle, Puzzle.Blocks));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
