#include "CenizaZoneSubsystem.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaSessionSubsystem.h"
#include "CenizaWorld.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaTravel, Log, All);

using namespace Ceniza;

/* Leaving a zone by an exit and coming back after falling. */

void UCenizaZoneSubsystem::CheckExits()
{
	const ACenizaPlayerCharacter* Character = Hero.Get();
	const FVector Location = Character->GetActorLocation();
	const FVector2D Where(Location.X, Location.Y);
	for (FExit& Exit : Exits)
	{
		if (!Exit.Area.IsInside(Where))
		{
			Exit.bArmed = true;
		}
		else if (Exit.bArmed && !Character->IsDefeated())
		{
			Exit.bArmed = false;
			if (const FExitDef* Def = Catalog->FindExit(Exit.Id))
			{
				Travel(Def->ToZone, Def->ToEntry);
				return;
			}
		}
	}
}

void UCenizaZoneSubsystem::Travel(FName ToZone, FName ToEntry)
{
	FProgress& Progress = Adventure->GetProgress();
	SyncHealth(Progress, Hero->GetHealth());
	// The data may name a zone whose level is not built yet: the player stays where it is.
	const bool bHasMap = FPackageName::DoesPackageExist(UCenizaAdventureSubsystem::MapPathForZone(ToZone));
	if (!TravelTo(Progress, *Catalog, {ToZone, ToEntry}, bHasMap))
	{
		UE_LOG(LogCenizaTravel, Warning, TEXT("No way to %s (%s): no such arrival point or no level."), *ToZone.ToString(),
			*ToEntry.ToString());
		return;
	}
	// The game is saved on arriving somewhere new.
	if (!Adventure->SaveGame())
	{
		Adventure->SetPendingNotice(TEXT("World.AutosaveFailed"));
	}
	OpenZone(ToZone);
}

void UCenizaZoneSubsystem::OpenZone(FName Zone)
{
	UGameInstance* Instance = GetWorld()->GetGameInstance();
	if (UCenizaSessionSubsystem* Session = Instance ? Instance->GetSubsystem<UCenizaSessionSubsystem>() : nullptr)
	{
		Session->SetEntry(ECenizaEntry::Adventure);
	}
	Phase = EPhase::Leaving;
	Prompt = FCenizaZonePrompt();
	UE_LOG(LogCenizaTravel, Log, TEXT("To the zone %s."), *Zone.ToString());
	UGameplayStatics::OpenLevel(GetWorld(), FName(*UCenizaAdventureSubsystem::MapPathForZone(Zone)));
}

void UCenizaZoneSubsystem::RespawnHero()
{
	ACenizaPlayerCharacter* Character = Hero.Get();
	if (Phase != EPhase::Running || !Character)
	{
		return;
	}
	const FRespawnResult Result = Respawn(Adventure->GetProgress(), *Catalog);
	if (Result.Place.Zone != ZoneId)
	{
		OpenZone(Result.Place.Zone);
		return;
	}
	FVector Location;
	double Yaw = 0.0;
	if (FindEntry(Result.Place.Entry, Location, Yaw))
	{
		Character->PlaceAt(Location, Yaw, false);
	}
	Character->Revive();
	RefreshHero(true);
	ClearSparks();
	if (Result.bResetEnemies && Enemies)
	{
		Enemies->ResetRoaming();
	}
	for (FExit& Exit : Exits)
	{
		Exit.bArmed = false;
	}
}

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
		UE_LOG(LogCenizaTravel, Display, TEXT("STATE no zone."));
		return;
	}
	const FProgress& Progress = Adventure->GetProgress();
	const ACenizaPlayerCharacter* Character = Hero.Get();
	const auto Join = [](const TArray<FName>& Names)
	{ return FString::JoinBy(Names, TEXT(","), [](const FName Name) { return Name.ToString(); }); };
	const FVector Where = Character ? Character->GetActorLocation() : FVector::ZeroVector;
	UE_LOG(LogCenizaTravel, Display,
		TEXT("STATE zone=%s entry=%s beacon=%s quarters=%d sparks=%d chests=[%s] puzzles=[%s] gates=[%s] flags=[%s] ")
			TEXT("at=(%.0f,%.0f,%.0f) armed=%d prompt=%s enemies=%d"),
		*Progress.Place.Zone.ToString(), *Progress.Place.Entry.ToString(), *Progress.Beacon.ToString(),
		Character ? Character->GetHealth().GetQuarters() : 0, GetSparks(), *Join(Progress.Chests), *Join(Progress.Puzzles),
		*Join(Progress.Gates), *Join(Progress.Flags), Where.X, Where.Y, Where.Z, Character && Character->IsArmed() ? 1 : 0,
		*Prompt.Key.ToString(), Enemies ? Enemies->GetActiveEnemyCount() : 0);
}
#endif
