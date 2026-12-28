#include "CenizaZoneSubsystem.h"

#include "CenizaAbilityEffects.h"
#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaBossSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaTravelSubsystem.h"
#include "CenizaWorld.h"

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
				Travel(*Def);
				return;
			}
		}
	}
}

bool UCenizaZoneSubsystem::IsTravelling() const
{
	return Journeys && Journeys->IsTravelling();
}

void UCenizaZoneSubsystem::Travel(const FExitDef& Exit)
{
	if (!Journeys || Journeys->IsTravelling())
	{
		return;
	}
	FProgress& Progress = Adventure->GetProgress();
	SyncHealth(Progress, Hero->GetHealth());
	if (!EnterZone(Progress, *Catalog, {Exit.ToZone, Exit.ToEntry}))
	{
		UE_LOG(
			LogCenizaTravel, Warning, TEXT("No way to %s (%s): no such arrival point."), *Exit.ToZone.ToString(), *Exit.ToEntry.ToString());
		return;
	}
	// The game is saved on leaving for somewhere new. If the level then does not open, the journey puts the saved place back.
	if (!Adventure->SaveGame())
	{
		Adventure->SetPendingNotice(TEXT("World.AutosaveFailed"));
	}
	Prompt = FCenizaZonePrompt();
	UE_LOG(LogCenizaTravel, Log, TEXT("To the zone %s."), *Exit.ToZone.ToString());
	Journeys->LeaveByExit(Exit);
}

void UCenizaZoneSubsystem::RespawnHero()
{
	ACenizaPlayerCharacter* Character = Hero.Get();
	if (Phase != EPhase::Running || !Character || IsTravelling())
	{
		return;
	}
	const FRespawnResult Result = Respawn(Adventure->GetProgress(), *Catalog);
	if (Result.Place.Zone != ZoneId)
	{
		if (Journeys)
		{
			Prompt = FCenizaZonePrompt();
			Journeys->Respawn(ZoneId, Result.Place.Zone);
		}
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

void UCenizaZoneSubsystem::ReturnHero(const FPlace& Place)
{
	ACenizaPlayerCharacter* Character = Hero.Get();
	if (Phase != EPhase::Running || !Character)
	{
		return;
	}
	const bool bFallen = Character->IsDefeated();
	FVector Location;
	double Yaw = 0.0;
	if (FindEntry(Place.Entry, Location, Yaw))
	{
		// Behind the ink: the camera may be turned to the way in, as when a level starts.
		Character->PlaceAt(Location, Yaw, true);
		Abilities.Reset(FVector2D(Location.X, Location.Y));
		Effects->EndShots();
		ShotHeights.Reset();
	}
	if (bFallen)
	{
		Character->Revive();
		ClearSparks();
		if (Enemies)
		{
			Enemies->ResetRoaming();
		}
		if (Boss)
		{
			Boss->ResetFight();
		}
	}
	RefreshHero(bFallen);
	for (FExit& Exit : Exits)
	{
		Exit.bArmed = false;
	}
}
