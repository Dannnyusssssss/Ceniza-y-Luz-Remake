// Development tools of a zone: nothing here exists in Shipping builds.
#include "CenizaZoneSubsystem.h"

#include "CenizaAbilityEffects.h"
#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaWorld.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Actor.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaZoneDebug, Log, All);

using namespace Ceniza;

#if !UE_BUILD_SHIPPING
bool UCenizaZoneSubsystem::DebugGoto(FName Kind, FName Id, const FVector2D& Offset)
{
	ACenizaPlayerCharacter* Character = Hero.Get();
	if (Phase != EPhase::Running || !Character)
	{
		return false;
	}
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		const AActor* Actor = Pieces[Index].Actor.Get();
		if (Actor && Actor->Tags.Num() >= 2 && Actor->Tags[0] == Id && Actor->Tags[1] == Kind)
		{
			const FVector Where(Items[Index].Pos.X + Offset.X, Items[Index].Pos.Y + Offset.Y, Character->GetActorLocation().Z + 60.0);
			// Facing the thing, so a capture shows it.
			const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(-Offset.Y, -Offset.X));
			Character->PlaceAt(Where, Yaw, true);
			return true;
		}
	}
	if (const AActor* Target = Kind == TEXT("PulseTarget") ? PulseSwitches.FindRef(Id).Get() : nullptr)
	{
		const FVector At = Target->GetActorLocation();
		const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(-Offset.Y, -Offset.X));
		return DebugPlace(FVector2D(At.X + Offset.X, At.Y + Offset.Y), Yaw);
	}
	for (const FExit& Exit : Exits)
	{
		if (Kind == TEXT("Exit") && Exit.Id == Id)
		{
			const FVector2D Centre = Exit.Area.GetCenter();
			Character->PlaceAt(FVector(Centre.X + Offset.X, Centre.Y + Offset.Y, Character->GetActorLocation().Z + 20.0), 0.0, true);
			return true;
		}
	}
	return false;
}

void UCenizaZoneSubsystem::DebugLogState() const
{
	if (Phase == EPhase::Off)
	{
		UE_LOG(LogCenizaZoneDebug, Display, TEXT("STATE no zone."));
		return;
	}
	const FProgress& Progress = Adventure->GetProgress();
	const ACenizaPlayerCharacter* Character = Hero.Get();
	const auto Join = [](const TArray<FName>& Names)
	{ return FString::JoinBy(Names, TEXT(","), [](const FName Name) { return Name.ToString(); }); };
	const FVector Where = Character ? Character->GetActorLocation() : FVector::ZeroVector;
	UE_LOG(LogCenizaZoneDebug, Display,
		TEXT("STATE zone=%s entry=%s beacon=%s quarters=%d sparks=%d chests=[%s] puzzles=[%s] gates=[%s] flags=[%s] ")
			TEXT("at=(%.0f,%.0f,%.0f) armed=%d prompt=%s enemies=%d abilities=[%s] objective=%s dashing=%d"),
		*Progress.Place.Zone.ToString(), *Progress.Place.Entry.ToString(), *Progress.Beacon.ToString(),
		Character ? Character->GetHealth().GetQuarters() : 0, GetSparks(), *Join(Progress.Chests), *Join(Progress.Puzzles),
		*Join(Progress.Gates), *Join(Progress.Flags), Where.X, Where.Y, Where.Z, Character && Character->IsArmed() ? 1 : 0,
		*Prompt.Key.ToString(), Enemies ? Enemies->GetActiveEnemyCount() : 0, *Join(Progress.Abilities), *GetObjectiveKey().ToString(),
		Abilities.IsDashing() ? 1 : 0);
}

bool UCenizaZoneSubsystem::DebugPlace(const FVector2D& At, double YawDegrees)
{
	ACenizaPlayerCharacter* Character = Hero.Get();
	if (Phase != EPhase::Running || !Character || !FMath::IsFinite(At.X) || !FMath::IsFinite(At.Y) || !FMath::IsFinite(YawDegrees))
	{
		return false;
	}
	const double HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const double Ground = GroundHeight(At, Character->GetActorLocation().Z - HalfHeight);
	Character->PlaceAt(FVector(At.X, At.Y, Ground + HalfHeight + 2.0), YawDegrees, true);
	return true;
}

bool UCenizaZoneSubsystem::DebugLearn(FName Ability)
{
	TArray<FName> Opened;
	if (Phase != EPhase::Running || !LearnAbility(Adventure->GetProgress(), *Catalog, Ability, Opened))
	{
		return false;
	}
	for (const FShrineDef& Shrine : Catalog->Shrines)
	{
		if (Shrine.Zone == ZoneId && Shrine.Ability == Ability)
		{
			Effects->SetLit(Shrine.Id, false);
		}
	}
	for (const FName Gate : Opened)
	{
		OpenGate(Gate, true);
	}
	Autosave();
	return true;
}

bool UCenizaZoneSubsystem::DebugGive(FName Item, int32 Amount)
{
	if (Phase != EPhase::Running || Amount <= 0 || !Catalog->FindItem(Item))
	{
		return false;
	}
	GrantItem(Adventure->GetProgress(), *Catalog, Item, Amount);
	RefreshHero(false);
	Autosave();
	return true;
}

bool UCenizaZoneSubsystem::DebugSolve(FName PuzzleId)
{
	TArray<FName> Opened;
	if (Phase != EPhase::Running || !SolvePuzzle(Adventure->GetProgress(), *Catalog, PuzzleId, Opened))
	{
		return false;
	}
	if (FZonePuzzle* Puzzle = FindPuzzle(PuzzleId))
	{
		Puzzle->State.Enter(*Puzzle->Def, true);
		PlaceBlocks(*Puzzle, false);
		PressSwitches(*Puzzle, false);
	}
	for (const FName Gate : Opened)
	{
		OpenGate(Gate, true);
	}
	Autosave();
	return true;
}

bool UCenizaZoneSubsystem::DebugTravel(FName ToZone, FName ToEntry)
{
	const FZoneDef* Zone = Phase == EPhase::Running ? Catalog->FindZone(ToZone) : nullptr;
	if (!Zone || Zone->Entries.IsEmpty())
	{
		return false;
	}
	FExitDef Exit;
	Exit.Zone = ZoneId;
	Exit.ToZone = ToZone;
	Exit.ToEntry = ToEntry.IsNone() ? Zone->Entries[0] : ToEntry;
	Travel(Exit);
	return IsTravelling();
}
#endif
