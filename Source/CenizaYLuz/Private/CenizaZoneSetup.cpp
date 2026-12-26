#include "CenizaZoneSubsystem.h"

#include "CenizaAbilityEffects.h"
#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaWorld.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaZoneSetup, Log, All);

using namespace Ceniza;

/*
 * Putting a zone in place: the actors of the map are found by their tags [id, kind] (attached pieces are tagged
 * [Part, id] plus their state, and decoration [Scenery, kind], see build_zones.py), and then made to match the progress.
 */

namespace
{
	/** The actor tags of the map (Content/Python/build_zones.py). */
	namespace ZoneKinds
	{
		const FName Npc(TEXT("Npc"));
		const FName Chest(TEXT("Chest"));
		const FName Beacon(TEXT("Beacon"));
		const FName Altar(TEXT("Altar"));
		const FName Gate(TEXT("Gate"));
		const FName Sign(TEXT("Sign"));
		const FName Switch(TEXT("Switch"));
		const FName PushBlock(TEXT("PushBlock"));
		const FName Reset(TEXT("Reset"));
		const FName Entry(TEXT("Entry"));
		const FName Exit(TEXT("Exit"));
		const FName Shrine(TEXT("Shrine"));
		const FName PulseTarget(TEXT("PulseTarget"));
		const FName Crack(TEXT("Crack"));
	} // namespace ZoneKinds

	const FName PartTag(TEXT("Part"));
	const FName SceneryTag(TEXT("Scenery"));

	/** How far above the ground the build script puts an arrival point. */
	constexpr double EntryPointHeight = 100.0;

	FVector2D Ground(const FVector& Location)
	{
		return FVector2D(Location.X, Location.Y);
	}
} // namespace

void UCenizaZoneSubsystem::Setup()
{
	Effects = NewObject<UCenizaAbilityEffects>(this);
	Effects->Load(*GetWorld());
	CollectActors();
	SetupPuzzles();
	ApplyProgress();
	PlaceHero();
	StartAbilities();
	StartEnemies();
	StartSparks();
	StartBoss();
	Phase = EPhase::Running;

	const FZoneDef* Zone = Catalog->FindZone(ZoneId);
	if (Zone)
	{
		Say(Zone->NameKey);
	}
	Say(Adventure->TakePendingNotice());
	UE_LOG(LogCenizaZoneSetup, Log, TEXT("Zone %s ready: %d things to use, %d puzzles, %d exits."), *ZoneId.ToString(), Items.Num(),
		Puzzles.Num(), Exits.Num());
}

void UCenizaZoneSubsystem::CollectActors()
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor->Tags.Num() >= 3 && Actor->Tags[0] == PartTag)
		{
			Effects->AddPart(*Actor);
		}
		if (Actor->Tags.Num() < 2 || Actor->Tags[0] == PartTag || Actor->Tags[0] == SceneryTag)
		{
			continue;
		}
		AddPiece(*Actor, Actor->Tags[0], Actor->Tags[1]);
	}
}

void UCenizaZoneSubsystem::AddPiece(AActor& Actor, FName Id, FName Kind)
{
	const FVector Location = Actor.GetActorLocation();
	if (Kind == ZoneKinds::Entry)
	{
		Entries.Add(Id, FTransform(Actor.GetActorRotation(), Location - FVector(0.0, 0.0, EntryPointHeight)));
		return;
	}
	if (Kind == ZoneKinds::Exit)
	{
		if (const UBoxComponent* Box = Actor.FindComponentByClass<UBoxComponent>())
		{
			const FVector Extent = Box->GetScaledBoxExtent();
			const FVector2D Half(Extent.X, Extent.Y);
			Exits.Add({Id, FBox2D(Ground(Location) - Half, Ground(Location) + Half), false});
		}
		return;
	}

	if (Kind == ZoneKinds::PulseTarget)
	{
		// Torches and prisms are not used by hand: no prompt, only the Pulse lights them.
		PulseSwitches.Add(Id, &Actor);
		return;
	}
	if (Kind == ZoneKinds::Crack)
	{
		CrackActors.Add(&Actor);
		// It holds pawns and nothing else: as a dynamic body the traces for ground, blows and projectiles (which ask for the
		// static world) pass over it.
		TInlineComponentArray<UPrimitiveComponent*> Bodies(&Actor);
		for (UPrimitiveComponent* Body : Bodies)
		{
			Body->SetCollisionObjectType(ECC_WorldDynamic);
		}
		return;
	}

	FInteractable Item;
	Item.Id = Id;
	Item.Pos = Ground(Location);
	FPiece Piece;
	Piece.Actor = &Actor;
	if (Kind == ZoneKinds::Npc)
	{
		Item.Kind = EInteractKind::Npc;
		Piece.PromptArg = FName(*FString::Printf(TEXT("Npc.%s.Name"), *Id.ToString()));
	}
	else if (Kind == ZoneKinds::Chest)
	{
		Item.Kind = EInteractKind::Chest;
	}
	else if (Kind == ZoneKinds::Beacon)
	{
		Item.Kind = EInteractKind::Beacon;
	}
	else if (Kind == ZoneKinds::Altar)
	{
		Item.Kind = EInteractKind::Altar;
	}
	else if (Kind == ZoneKinds::Sign)
	{
		Item.Kind = EInteractKind::Sign;
	}
	else if (Kind == ZoneKinds::Shrine)
	{
		const FShrineDef* Shrine = Catalog->FindShrine(Id);
		if (!Shrine)
		{
			return;
		}
		Item.Kind = EInteractKind::Shrine;
		Item.Ability = Shrine->Ability;
	}
	else if (Kind == ZoneKinds::Gate)
	{
		Item.Kind = EInteractKind::Gate;
		const FVector Scale = Actor.GetActorScale3D();
		// The blocker is the engine's cube of 100 cm, scaled to the size of the gate.
		Item.HalfSize = FMath::Max(Scale.X, Scale.Y) * 50.0;
		Gates.Add(Id, &Actor);
	}
	else if (Kind == ZoneKinds::Switch)
	{
		Item.Kind = EInteractKind::Switch;
	}
	else if (Kind == ZoneKinds::PushBlock)
	{
		Item.Kind = EInteractKind::Block;
	}
	else if (Kind == ZoneKinds::Reset)
	{
		Item.Kind = EInteractKind::Reset;
	}
	else
	{
		return;
	}
	Items.Add(Item);
	Pieces.Add(Piece);
}

void UCenizaZoneSubsystem::SetupPuzzles()
{
	for (const FPuzzleDef& Def : Catalog->Puzzles)
	{
		if (Def.Zone != ZoneId)
		{
			continue;
		}
		FZonePuzzle& Puzzle = Puzzles.AddDefaulted_GetRef();
		Puzzle.Def = &Def;
		Puzzle.State.Enter(Def, Adventure->GetProgress().IsPuzzleSolved(Def.Id));
		const FString Prefix = Def.Id.ToString() + TEXT(".");

		for (int32 Block = 0; Block < Def.Blocks.Num(); ++Block)
		{
			const int32 Index = FindPiece(EInteractKind::Block, FName(*FString::Printf(TEXT("%sBlock%02d"), *Prefix, Block + 1)));
			AActor* Actor = Index != INDEX_NONE ? Pieces[Index].Actor.Get() : nullptr;
			Puzzle.Blocks.Add(Actor);
			if (Actor)
			{
				Puzzle.BlockHeight = Actor->GetActorLocation().Z;
				Items[Index].Puzzle = Def.Id;
				Items[Index].Block = Block;
				Items[Index].HalfSize = Def.CellSize * 0.5;
			}
		}
		for (int32 Switch = 0; Switch < Def.Switches.Num(); ++Switch)
		{
			const int32 Index = Def.NeedsPulse() ? INDEX_NONE : FindPiece(EInteractKind::Switch, Def.Switches[Switch]);
			AActor* Actor = Index != INDEX_NONE ? Pieces[Index].Actor.Get() : nullptr;
			if (Def.NeedsPulse())
			{
				Actor = PulseSwitches.FindRef(Def.Switches[Switch]).Get();
			}
			Puzzle.Switches.Add(Actor);
			Puzzle.SwitchHomes.Add(Actor ? Actor->GetActorLocation() : FVector::ZeroVector);
			if (Actor && Index != INDEX_NONE)
			{
				Items[Index].Puzzle = Def.Id;
				if (Def.Symbols.IsValidIndex(Switch))
				{
					Pieces[Index].PromptArg = FName(*(TEXT("Symbol.") + Def.Symbols[Switch].ToString()));
				}
			}
		}
		for (FInteractable& Item : Items)
		{
			if (Item.Kind == EInteractKind::Reset && Item.Id.ToString().StartsWith(Prefix))
			{
				Item.Puzzle = Def.Id;
			}
		}
	}
}

void UCenizaZoneSubsystem::ApplyProgress()
{
	FProgress& Progress = Adventure->GetProgress();
	TArray<FName> Opened;
	RefreshGates(Progress, *Catalog, Opened);
	for (const TPair<FName, TWeakObjectPtr<AActor>>& Gate : Gates)
	{
		if (Progress.IsGateOpen(Gate.Key))
		{
			OpenGate(Gate.Key, false);
		}
	}
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		AActor* Actor = Pieces[Index].Actor.Get();
		if (!Actor)
		{
			continue;
		}
		if (Items[Index].Kind == EInteractKind::Chest && Progress.IsChestOpen(Items[Index].Id))
		{
			OpenChestLid(*Actor, false);
		}
		else if (Items[Index].Kind == EInteractKind::Altar && Progress.HasFlag(StoryFlags::BladeTaken))
		{
			Actor->SetActorHiddenInGame(true);
		}
		else if (Items[Index].Kind == EInteractKind::Shrine)
		{
			Effects->SetLit(Items[Index].Id, !Progress.HasAbility(Items[Index].Ability));
		}
	}
	for (FZonePuzzle& Puzzle : Puzzles)
	{
		PlaceBlocks(Puzzle, false);
		PressSwitches(Puzzle, false);
	}
}

bool UCenizaZoneSubsystem::FindEntry(FName Entry, FVector& OutLocation, double& OutYaw) const
{
	const FTransform* Found = Entries.Find(Entry);
	if (!Found)
	{
		return false;
	}
	OutLocation = Found->GetLocation();
	OutYaw = Found->Rotator().Yaw;
	if (const ACenizaPlayerCharacter* Character = Hero.Get())
	{
		// The capsule stands on the ground, with a hair of room so it does not start inside it.
		OutLocation.Z += Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0;
	}
	return true;
}

void UCenizaZoneSubsystem::PlaceHero()
{
	ACenizaPlayerCharacter* Character = Hero.Get();
	FProgress& Progress = Adventure->GetProgress();
	if (Progress.Place.Zone != ZoneId)
	{
		// The map was opened directly (development): arrive at the zone's first entry.
		const FZoneDef* Zone = Catalog->FindZone(ZoneId);
		if (Zone && !Zone->Entries.IsEmpty())
		{
			Progress.Place = {ZoneId, Zone->Entries[0]};
		}
	}
	FVector Location;
	double Yaw = 0.0;
	if (FindEntry(Progress.Place.Entry, Location, Yaw))
	{
		Character->PlaceAt(Location, Yaw, true);
	}
	else
	{
		UE_LOG(LogCenizaZoneSetup, Warning, TEXT("The map has no arrival point %s."), *Progress.Place.Entry.ToString());
	}
	RefreshHero(true);
}

void UCenizaZoneSubsystem::StartEnemies()
{
	Enemies = GetWorld()->GetSubsystem<UCenizaArenaSubsystem>();
	TArray<FCenizaRoamSpawn> Spawns;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const AActor* Actor = *It;
		const FEnemyGroupDef* Group = Actor->Tags.Num() >= 2 ? Catalog->FindEnemyGroup(Actor->Tags[0]) : nullptr;
		if (!Group || Group->Zone != ZoneId || Actor->Tags[0] == PartTag)
		{
			continue;
		}
		const FVector Centre = Actor->GetActorLocation();
		for (int32 Index = 0; Index < Group->Kinds.Num(); ++Index)
		{
			FCenizaRoamSpawn Spawn;
			Spawn.Kind = Group->Kinds[Index];
			const FVector2D Where = GroupPosition(Ground(Centre), Group->Spread, Index, Group->Kinds.Num(), Spawn.YawRadians);
			// On the ground under the point: the hills of the zone rise and fall around the group.
			FHitResult Hit;
			const bool bHit = GetWorld()->LineTraceSingleByChannel(
				Hit, FVector(Where.X, Where.Y, Centre.Z + 500.0), FVector(Where.X, Where.Y, Centre.Z - 500.0), ECC_Visibility);
			Spawn.Location = FVector(Where.X, Where.Y, bHit ? Hit.ImpactPoint.Z : Centre.Z);
			Spawns.Add(Spawn);
		}
	}
	if (Enemies && !Spawns.IsEmpty())
	{
		Enemies->StartRoaming(Hero.Get(), Spawns);
	}
}
