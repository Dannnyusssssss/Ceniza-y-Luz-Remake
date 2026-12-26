#include "CenizaZoneSubsystem.h"

#include "CenizaAbilityEffects.h"
#include "CenizaAdventureSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaWorld.h"
#include "Components/SceneComponent.h"

using namespace Ceniza;

/*
 * The two kinds of puzzle: blocks pushed over plates and switches used in order. A switch is a stone used by hand, or a
 * torch or a prism that only the Pulse lights.
 */

namespace
{
	constexpr double BlockSlideSeconds = 0.25;
	constexpr double SwitchSlideSeconds = 0.2;
	/** How far a switch stone that was used sinks: seen by its height, not by a colour or a flash. */
	constexpr double SwitchPressDepth = 25.0;
} // namespace

void UCenizaZoneSubsystem::UseSwitch(FName PuzzleId, FName SwitchId)
{
	FZonePuzzle* Puzzle = FindPuzzle(PuzzleId);
	if (!Puzzle)
	{
		return;
	}
	const ESwitchResult Result = Puzzle->State.PressSwitch(*Puzzle->Def, SwitchId);
	if (Result == ESwitchResult::Ignored)
	{
		return;
	}
	PressSwitches(*Puzzle, true);
	if (Result == ESwitchResult::Solved)
	{
		Solved(*Puzzle);
	}
	else
	{
		Say(Result == ESwitchResult::Advance ? TEXT("World.SwitchOk") : TEXT("World.SwitchWrong"));
	}
}

bool UCenizaZoneSubsystem::IsSwitchDone(const FZonePuzzle& Puzzle, int32 Index) const
{
	// The ones already right are the first of the order.
	const int32 Step = Puzzle.Def->Order.IndexOfByKey(Puzzle.Def->Switches[Index]);
	return Puzzle.State.IsSolved() || (Step != INDEX_NONE && Step < Puzzle.State.GetPressed());
}

void UCenizaZoneSubsystem::PressSwitches(FZonePuzzle& Puzzle, bool bSlide)
{
	const FPuzzleDef& Def = *Puzzle.Def;
	for (int32 Index = 0; Index < Puzzle.Switches.Num(); ++Index)
	{
		const bool bDown = IsSwitchDone(Puzzle, Index);
		if (Def.NeedsPulse())
		{
			// A torch or a prism does not move: it is lit or not.
			Effects->SetLit(Def.Switches[Index], bDown);
			continue;
		}
		AActor* Actor = Puzzle.Switches[Index].Get();
		if (!Actor || !Actor->GetRootComponent())
		{
			continue;
		}
		const FVector Where = Puzzle.SwitchHomes[Index] - FVector(0.0, 0.0, bDown ? SwitchPressDepth : 0.0);
		Slide(*Actor->GetRootComponent(), Where, Actor->GetActorRotation(), bSlide ? SwitchSlideSeconds : 0.0);
	}
}

bool UCenizaZoneSubsystem::IsSliding(const FZonePuzzle& Puzzle) const
{
	for (const TWeakObjectPtr<AActor>& Block : Puzzle.Blocks)
	{
		const USceneComponent* Root = Block.IsValid() ? Block->GetRootComponent() : nullptr;
		if (Root && Tweens.ContainsByPredicate([Root](const FTween& Tween) { return Tween.Target.Get() == Root; }))
		{
			return true;
		}
	}
	return false;
}

void UCenizaZoneSubsystem::PushBlockPiece(int32 Index)
{
	const ACenizaPlayerCharacter* Character = Hero.Get();
	FZonePuzzle* Puzzle = FindPuzzle(Items[Index].Puzzle);
	// A block still sliding finishes first.
	if (!Character || !Puzzle || IsSliding(*Puzzle))
	{
		return;
	}
	const FVector Location = Character->GetActorLocation();
	const FIntPoint Direction = PushDirection(FVector2D(Location.X, Location.Y), Items[Index].Pos);
	const EPushResult Result = Puzzle->State.PushBlock(*Puzzle->Def, Items[Index].Block, Direction);
	if (Result == EPushResult::Blocked)
	{
		Say(TEXT("World.BlockStuck"));
	}
	else if (Result == EPushResult::Moved || Result == EPushResult::Solved)
	{
		PlaceBlocks(*Puzzle, true);
		if (Result == EPushResult::Solved)
		{
			Solved(*Puzzle);
		}
	}
}

void UCenizaZoneSubsystem::ResetBlocks(FName PuzzleId)
{
	FZonePuzzle* Puzzle = FindPuzzle(PuzzleId);
	if (Puzzle && Puzzle->State.Reset(*Puzzle->Def))
	{
		PlaceBlocks(*Puzzle, true);
		Say(TEXT("World.PuzzleReset"));
	}
}

void UCenizaZoneSubsystem::PlaceBlocks(FZonePuzzle& Puzzle, bool bSlide)
{
	const TArray<FIntPoint>& Cells = Puzzle.State.GetBlocks();
	for (int32 Block = 0; Block < Puzzle.Blocks.Num() && Block < Cells.Num(); ++Block)
	{
		AActor* Actor = Puzzle.Blocks[Block].Get();
		if (!Actor || !Actor->GetRootComponent())
		{
			continue;
		}
		const FVector2D Centre = CellCenter(*Puzzle.Def, Cells[Block]);
		Slide(*Actor->GetRootComponent(), FVector(Centre.X, Centre.Y, Puzzle.BlockHeight), Actor->GetActorRotation(),
			bSlide ? BlockSlideSeconds : 0.0);
		for (FInteractable& Item : Items)
		{
			if (Item.Kind == EInteractKind::Block && Item.Puzzle == Puzzle.Def->Id && Item.Block == Block)
			{
				Item.Pos = Centre;
			}
		}
	}
}

void UCenizaZoneSubsystem::Solved(const FZonePuzzle& Puzzle)
{
	TArray<FName> Opened;
	if (!SolvePuzzle(Adventure->GetProgress(), *Catalog, Puzzle.Def->Id, Opened))
	{
		return;
	}
	for (const FName Gate : Opened)
	{
		OpenGate(Gate, true);
	}
	Say(TEXT("World.PuzzleSolved"));
	Autosave();
}
