#include "CenizaZoneSubsystem.h"

#include "CenizaAbilityEffects.h"
#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaBossSubsystem.h"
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
		if (!TouchesExit(Exit.Area, Where, Catalog->PlayerRadius))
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
		Abilities.Reset(FVector2D(Location.X, Location.Y));
		Effects->EndShots();
		ShotHeights.Reset();
	}
	Character->Revive();
	RefreshHero(true);
	ClearSparks();
	if (Result.bResetEnemies && Enemies)
	{
		Enemies->ResetRoaming();
	}
	if (Boss)
	{
		Boss->ResetFight();
	}
	for (FExit& Exit : Exits)
	{
		Exit.bArmed = false;
	}
}
