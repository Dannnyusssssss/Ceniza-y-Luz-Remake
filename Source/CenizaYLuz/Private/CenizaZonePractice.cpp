#include "CenizaAbilityEffects.h"
#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaZoneSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

using namespace Ceniza;

/*
 * The practice arena is no zone (no map pieces, no progress, nothing saved), but the Pulse and the Dash work there, both
 * learnt. IsInZone and IsReady stay false: only the abilities run.
 */

void UCenizaZoneSubsystem::StartPractice(ACenizaPlayerCharacter& InHero)
{
	StopZone();
	UWorld* World = GetWorld();
	const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
	Adventure = Instance ? Instance->GetSubsystem<UCenizaAdventureSubsystem>() : nullptr;
	Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	if (!Catalog)
	{
		return;
	}
	Enemies = World->GetSubsystem<UCenizaArenaSubsystem>();
	Hero = &InHero;
	ZoneId = FName();
	PracticeProgress = FProgress();
	PracticeProgress.Abilities = {AbilityIds::Pulse, AbilityIds::Dash};
	bPractice = true;
	Effects = NewObject<UCenizaAbilityEffects>(this);
	Effects->Load(*World);
	StartAbilities();
}

void UCenizaZoneSubsystem::ResetPractice()
{
	const ACenizaPlayerCharacter* Character = Hero.Get();
	if (!bPractice || !Character)
	{
		return;
	}
	Abilities.Reset(FVector2D(Character->GetActorLocation()));
	ShotHeights.Reset();
	if (Effects)
	{
		Effects->EndShots();
		Effects->StopTrail();
	}
}

FProgress& UCenizaZoneSubsystem::AbilityProgress()
{
	return bPractice ? PracticeProgress : Adventure->GetProgress();
}
