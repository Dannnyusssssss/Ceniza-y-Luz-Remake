#include "CenizaZoneSubsystem.h"

#include "CenizaAbilityEffects.h"
#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaBossSubsystem.h"
#include "CenizaCombatSubsystem.h"
#include "CenizaFeedbackSubsystem.h"
#include "CenizaObjectives.h"
#include "CenizaPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaAbilities, Log, All);

using namespace Ceniza;

/*
 * The abilities in the world (the cracks and the way of the Dash: CenizaZoneCracks.cpp). The rules are Ceniza::FAbilityRunner; here it is
 * told what stands around that only the engine knows, its hits reach enemies and torches, and what happens is shown. The camera is only
 * read.
 */

namespace
{
	/** A shot follows rises of the ground up to this much per step. */
	constexpr double ShotGroundReach = 100.0;
	/** Room for what a Pulse can reach: the enemies of a zone, their projectiles and the pieces of its puzzles. */
	constexpr int32 TargetReserve = 64;
	constexpr int32 AbilityEventReserve = 32;
	/** A switch is named by its puzzle and its index in it. */
	constexpr int32 SwitchesPerPuzzle = 100;
	FVector2D Flat(const FVector& Location)
	{
		return FVector2D(Location.X, Location.Y);
	}
} // namespace

void UCenizaZoneSubsystem::StartAbilities()
{
	PulseTargets.Reserve(TargetReserve);
	PulseHits.Reserve(MaxPulseShots * 2);
	AbilityEvents.Reserve(AbilityEventReserve);
	ShotHeights.Reset();
	const ACenizaPlayerCharacter* Character = Hero.Get();
	Abilities = FAbilityRunner();
	Abilities.Enter(*Catalog, ZoneId, AbilityProgress(), Character ? Flat(Character->GetActorLocation()) : FVector2D::ZeroVector);
}

void UCenizaZoneSubsystem::StopAbilities()
{
	if (Effects)
	{
		Effects->Clear();
		Effects = nullptr;
	}
	Abilities = FAbilityRunner();
	PulseSwitches.Reset();
	CrackActors.Reset();
	PulseTargets.Reset();
	PulseHits.Reset();
	AbilityEvents.Reset();
	ShotHeights.Reset();
}

bool UCenizaZoneSubsystem::AuthorizeFlash() const
{
	const UGameInstance* Instance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	UCenizaFeedbackSubsystem* Feedback = Instance ? Instance->GetSubsystem<UCenizaFeedbackSubsystem>() : nullptr;
	// Without the limiter nothing flashes.
	return Feedback && Feedback->AuthorizeFlash();
}

void UCenizaZoneSubsystem::GatherPulseTargets()
{
	if (Enemies)
	{
		Enemies->GatherPulseTargets(PulseTargets);
	}
	if (Boss)
	{
		Boss->GatherPulseTargets(PulseTargets);
	}
	for (int32 PuzzleIndex = 0; PuzzleIndex < Puzzles.Num(); ++PuzzleIndex)
	{
		const FZonePuzzle& Puzzle = Puzzles[PuzzleIndex];
		if (!Puzzle.Def->NeedsPulse())
		{
			continue;
		}
		for (int32 Index = 0; Index < Puzzle.Switches.Num(); ++Index)
		{
			const AActor* Actor = Puzzle.Switches[Index].Get();
			if (Actor && !IsSwitchDone(Puzzle, Index))
			{
				const EPulseTargetKind Kind = Puzzle.Def->Piece == EPuzzlePiece::Prism ? EPulseTargetKind::Prism : EPulseTargetKind::Torch;
				PulseTargets.Add(
					{PuzzleIndex * SwitchesPerPuzzle + Index, Kind, Flat(Actor->GetActorLocation()), Catalog->Pulse.PieceRadius});
			}
		}
	}
}

FAbilityStart UCenizaZoneSubsystem::StepAbilities(const FAbilityIntent& Intent, int64 Step)
{
	ACenizaPlayerCharacter* Character = Hero.Get();
	FAbilityStart Start;
	if (!AbilitiesRun() || !Character)
	{
		return Start;
	}
	const FVector2D Position = Flat(Character->GetActorLocation());
	// The barrier of a boss fight stops the Dash and the shots while it stands.
	Abilities.SetSeal(Boss ? Boss->GetSealArea() : FBox2D(ForceInit));
	AbilityEvents.Reset();
	PulseHits.Reset();
	PulseTargets.Reset();
	if (Intent.bPulse || !Abilities.GetPulse().GetShots().IsEmpty())
	{
		GatherPulseTargets();
	}

	const bool bWasDashing = Abilities.IsDashing();
	// The body of the boss: the Dash goes through it but does not end inside.
	FAbilityIntent Asked = Intent;
	FSolidCircle Body;
	if (Boss && Boss->GetBody(Body))
	{
		Asked.Body = &Body;
	}
	Start = Abilities.TryStart(
		*Catalog, AbilityProgress(), Asked, Position, PulseTargets,
		[this](const FVector2D& From, const FVector2D& Direction, double Distance) { return SweepDash(From, Direction, Distance); }, Step,
		AbilityEvents);
	Abilities.Advance(FixedStepSeconds, *Catalog, PulseTargets, Step, AbilityEvents, PulseHits);
	if (Boss && (bWasDashing || Start.bDash))
	{
		Boss->NotifyDash(Abilities.GetDash().GetPreviousPosition(), Abilities.GetDash().GetPosition(), Step, AbilityEvents);
	}

	if (Start.bPulse)
	{
		UE_LOG(LogCenizaAbilities, Log, TEXT("Pulse fired from (%.0f,%.0f) toward %.0f degrees."), Position.X, Position.Y,
			FMath::RadiansToDegrees(Start.Yaw));
		const double Ground = Character->GetActorLocation().Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		if (AuthorizeFlash())
		{
			Effects->Cast(*Character->GetMesh(), FVector(Position.X, Position.Y, Ground + Catalog->Pulse.ShotHeight),
				FRotator(0.0, FMath::RadiansToDegrees(Start.Yaw), 0.0));
		}
	}
	if (Start.bDash)
	{
		UE_LOG(LogCenizaAbilities, Log, TEXT("Dash from (%.0f,%.0f) to (%.0f,%.0f), %d barriers broken."), Start.DashFrom.X,
			Start.DashFrom.Y, Start.DashTo.X, Start.DashTo.Y, Start.Broken.Num());
		if (USceneComponent* Root = Character->GetRootComponent())
		{
			Effects->StartTrail(*Root, IsReduceMotion());
		}
		for (const FName Gate : Start.Broken)
		{
			BreakBarrier(Gate);
		}
		if (!Start.Broken.IsEmpty())
		{
			Say(TEXT("World.GateShattered"));
			Autosave();
		}
	}
	else if (bWasDashing && !Abilities.IsDashing())
	{
		Effects->StopTrail();
	}

	ApplyPulseHits(Step);
	StopShotsAtObstacles();
	EndShotVisuals();
	return Start;
}

void UCenizaZoneSubsystem::ApplyPulseHits(int64 Step)
{
	UCenizaCombatSubsystem* Combat = GetWorld()->GetSubsystem<UCenizaCombatSubsystem>();
	for (const FPulseHit& Hit : PulseHits)
	{
		if (ACenizaPlayerCharacter* Character = Hero.Get())
		{
			Character->NotifyPulseHit(Hit);
		}
		switch (Hit.Kind)
		{
			case EPulseTargetKind::Enemy:
				if (Combat)
				{
					Combat->ResolveShot(Hit.TargetId, Hit.ShotId, Hit.Damage, Hit.From, Step, AbilityEvents);
				}
				break;
			case EPulseTargetKind::Boss:
				if (Boss)
				{
					Boss->ResolveShot(Hit.ShotId, Hit.Damage, Step, AbilityEvents);
				}
				break;
			case EPulseTargetKind::Projectile:
				// A shard of the boss or an arrow of a Shooter.
				if (!(Boss && Boss->CutShard(Hit.TargetId)) && Enemies)
				{
					Enemies->CutProjectile(Hit.TargetId);
				}
				break;
			case EPulseTargetKind::Torch:
			case EPulseTargetKind::Prism:
			{
				const int32 PuzzleIndex = Hit.TargetId / SwitchesPerPuzzle;
				const int32 Index = Hit.TargetId % SwitchesPerPuzzle;
				if (Puzzles.IsValidIndex(PuzzleIndex) && Puzzles[PuzzleIndex].Def->Switches.IsValidIndex(Index))
				{
					const FPuzzleDef& Def = *Puzzles[PuzzleIndex].Def;
					UE_LOG(LogCenizaAbilities, Log, TEXT("The Pulse reached %s."), *Def.Switches[Index].ToString());
					UseSwitch(Def.Id, Def.Switches[Index]);
				}
				break;
			}
			default:
				break;
		}
	}
}

void UCenizaZoneSubsystem::StopShotsAtObstacles()
{
	const ACenizaPlayerCharacter* Character = Hero.Get();
	const TConstArrayView<FPulseShot> Shots = Abilities.GetPulse().GetShots();
	if (!Character || Shots.IsEmpty())
	{
		return;
	}
	const double Feet = Character->GetActorLocation().Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	// Torches and prisms still unlit are targets, not obstacles; lit ones are pieces like any other.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CenizaPulse), false, Character);
	for (const FZonePuzzle& Puzzle : Puzzles)
	{
		for (int32 Index = 0; Puzzle.Def->NeedsPulse() && Index < Puzzle.Switches.Num(); ++Index)
		{
			if (Puzzle.Switches[Index].IsValid() && !IsSwitchDone(Puzzle, Index))
			{
				Query.AddIgnoredActor(Puzzle.Switches[Index].Get());
			}
		}
	}
	const FCollisionShape Probe = FCollisionShape::MakeSphere(static_cast<float>(Catalog->Pulse.Radius));
	const TArray<FBox2D>& Cracks = Abilities.GetObstacles().Cracks;
	for (int32 Index = Shots.Num() - 1; Index >= 0; --Index)
	{
		const FPulseShot Shot = Abilities.GetPulse().GetShots()[Index];
		FShotHeight* Height = ShotHeights.FindByPredicate([&Shot](const FShotHeight& Entry) { return Entry.Id == Shot.Id; });
		if (!Height)
		{
			Height = &ShotHeights.Add_GetRef({Shot.Id, Feet});
		}
		const double Before = Height->Ground;
		// Over a crack it keeps its height: it does not dip into it.
		const bool bOverCrack = Cracks.ContainsByPredicate([&Shot](const FBox2D& Crack) { return Crack.IsInside(Shot.Position); });
		double Ground = Before;
		if (!bOverCrack && GroundTrace.FindGround(*GetWorld(), Shot.Position, Before + ShotGroundReach, Before - ShotGroundReach, Ground))
		{
			Height->Ground = Ground;
		}
		const FVector From(Shot.Previous.X, Shot.Previous.Y, Before + Catalog->Pulse.ShotHeight);
		const FVector To(Shot.Position.X, Shot.Position.Y, Height->Ground + Catalog->Pulse.ShotHeight);
		FHitResult Hit;
		// Visibility: the cracks and the pawns let it through.
		if (GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Visibility, Probe, Query))
		{
			Abilities.GetMutablePulse().Stop(Shot.Id, Flat(Hit.Location));
		}
	}
}

void UCenizaZoneSubsystem::EndShotVisuals()
{
	const ACenizaPlayerCharacter* Character = Hero.Get();
	for (const FPulseEnd& End : Abilities.GetPulse().GetEnded())
	{
		const int32 Index = ShotHeights.IndexOfByPredicate([&End](const FShotHeight& Entry) { return Entry.Id == End.ShotId; });
		double Ground = Index != INDEX_NONE ? ShotHeights[Index].Ground : 0.0;
		if (Index == INDEX_NONE && Character)
		{
			Ground = Character->GetActorLocation().Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		}
		const FVector Where(End.Position.X, End.Position.Y, Ground + Catalog->Pulse.ShotHeight);
		Effects->EndShot(End.ShotId, Where);
		if (End.bStopped && AuthorizeFlash())
		{
			Effects->Impact(Where);
		}
		if (Index != INDEX_NONE)
		{
			ShotHeights.RemoveAtSwap(Index, EAllowShrinking::No);
		}
	}
}

void UCenizaZoneSubsystem::ShowShots(double Alpha)
{
	if (!AbilitiesRun() || !Effects)
	{
		return;
	}
	for (const FPulseShot& Shot : Abilities.GetPulse().GetShots())
	{
		const FShotHeight* Height = ShotHeights.FindByPredicate([&Shot](const FShotHeight& Entry) { return Entry.Id == Shot.Id; });
		if (Height)
		{
			const FVector2D At = FMath::Lerp(Shot.Previous, Shot.Position, FMath::Clamp(Alpha, 0.0, 1.0));
			Effects->ShowShot(Shot.Id, FVector(At.X, At.Y, Height->Ground + Catalog->Pulse.ShotHeight));
		}
	}
}

void UCenizaZoneSubsystem::BreakBarrier(FName Gate)
{
	const TWeakObjectPtr<AActor>* Found = Gates.Find(Gate);
	AActor* Actor = Found ? Found->Get() : nullptr;
	if (!Actor)
	{
		return;
	}
	// The way is clear at once; the pieces come apart after it.
	TArray<AActor*> Attached;
	Actor->GetAttachedActors(Attached, true, true);
	Actor->SetActorEnableCollision(false);
	for (AActor* Part : Attached)
	{
		Part->SetActorEnableCollision(false);
	}
	const FVector Centre = Actor->GetActorLocation();
	Effects->BreakBarrier(Gate, Centre, IsReduceMotion());
	if (AuthorizeFlash())
	{
		// The dust is spread along the barrier.
		const FVector Scale = Actor->GetActorScale3D();
		Effects->Shatter(Centre, FRotator(0.0, Scale.Y > Scale.X ? 90.0 : 0.0, 0.0));
	}
}

void UCenizaZoneSubsystem::InterruptDash()
{
	if (Abilities.IsDashing())
	{
		Abilities.Interrupt();
		if (Effects)
		{
			Effects->StopTrail();
		}
	}
}

FName UCenizaZoneSubsystem::GetObjectiveKey() const
{
	return Phase == EPhase::Running && Adventure ? CurrentObjective(Adventure->GetProgress()) : FName();
}

bool UCenizaZoneSubsystem::GetAbilityState(FName Ability, double& OutFractionLeft, double& OutSecondsLeft) const
{
	if (!AbilitiesRun() || !Adventure || !(bPractice ? PracticeProgress : Adventure->GetProgress()).HasAbility(Ability))
	{
		return false;
	}
	const FCooldown& Wait = Ability == AbilityIds::Dash ? Abilities.GetDash().GetCooldown() : Abilities.GetPulse().GetCooldown();
	OutFractionLeft = Wait.GetFractionLeft();
	OutSecondsLeft = Wait.GetSecondsLeft();
	return true;
}
