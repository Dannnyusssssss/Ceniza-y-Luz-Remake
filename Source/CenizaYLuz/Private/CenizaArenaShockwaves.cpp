#include "CenizaArenaSubsystem.h"

#include "CenizaCombatSubsystem.h"
#include "CenizaEnemyActor.h"
#include "CenizaFixedStep.h"
#include "CenizaGroundLine.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaShockwaves, Log, All);

using namespace Ceniza;

/*
 * The stone waves of the Brutes. The field (Ceniza::FShockwaveField) runs them and decides what they hurt; here the engine says
 * where walls stand and the ground rises. What is seen of them is UCenizaCombatEffectsSubsystem's.
 */

void UCenizaArenaSubsystem::StartShockwave(const ACenizaEnemy& Source, const FShockwaveSpawn& Spawn)
{
	const int32 Id = Shockwaves.Spawn(Spawn);
	if (Id == INDEX_NONE)
	{
		UE_LOG(LogCenizaShockwaves, Log, TEXT("Enemy %d could not send its wave: too many at once."), Spawn.SourceId);
		return;
	}
	const double Feet = Source.GetActorLocation().Z - Source.GetSimpleCollisionHalfHeight();
	WaveHeights.Add({Id, Feet});
}

void UCenizaArenaSubsystem::StepShockwaves(const FProjectileTarget& Target)
{
	if (Shockwaves.GetWaves().IsEmpty() && WaveHeights.IsEmpty())
	{
		return;
	}
	// Walls at the height of the blade, as for any blow: what is lower does not stop it.
	const auto IsBlocked = [this](const FShockwave& Wave, const FVector2D& From, const FVector2D& To)
	{
		double Ground = 0.0;
		return GetShockwaveGround(Wave.Id, Ground) &&
			   WaveTrace.IsWallBetween(*GetWorld(), FVector(From.X, From.Y, Ground), To, UCenizaCombatSubsystem::BladeLineRadius,
				   UCenizaCombatSubsystem::BladeLineHeight, nullptr);
	};
	Contacts.Reset();
	FDodgedAttacks Dodged;
	Shockwaves.Advance(FixedStepSeconds, Target, IsBlocked, Contacts, &Dodged);
	for (const uint64 Attack : Dodged)
	{
		OnAttackDodged.Broadcast(Attack);
	}
	for (const FProjectileContact& Contact : Contacts)
	{
		UE_LOG(LogCenizaShockwaves, Log, TEXT("The wave of enemy %d reached the player (%.0f quarters of heart)."), Contact.SourceId,
			Contact.Damage);
		OnProjectileContact.Broadcast(Contact);
	}

	// The ground under each front.
	const auto FindGround = [this](const FVector2D& At, double HighestZ, double LowestZ, double& OutZ)
	{ return WaveTrace.FindGround(*GetWorld(), At, HighestZ, LowestZ, OutZ); };
	for (const FShockwave& Wave : Shockwaves.GetWaves())
	{
		if (FWaveHeight* Height = WaveHeights.FindByPredicate([&Wave](const FWaveHeight& Entry) { return Entry.Id == Wave.Id; }))
		{
			Height->Ground = FollowGround(Wave.GetFront(), Height->Ground, Wave.Speed * FixedStepSeconds, FindGround);
		}
	}
	for (const FShockwaveEnd& End : Shockwaves.GetEnded())
	{
		WaveHeights.RemoveAll([&End](const FWaveHeight& Entry) { return Entry.Id == End.Id; });
		FLogicEvent Ended;
		Ended.Type = ELogicEventType::ShockwaveEnded;
		Ended.Step = StepIndex;
		Ended.SourceId = End.Id;
		Ended.Value = End.bStopped ? 1.0f : 0.0f;
		Events.Add(Ended);
	}
}

void UCenizaArenaSubsystem::ClearShockwaves()
{
	Shockwaves.Clear();
	WaveHeights.Reset();
}

bool UCenizaArenaSubsystem::GetShockwaveGround(int32 WaveId, double& OutZ) const
{
	const FWaveHeight* Height = WaveHeights.FindByPredicate([WaveId](const FWaveHeight& Entry) { return Entry.Id == WaveId; });
	if (Height)
	{
		OutZ = Height->Ground;
	}
	return Height != nullptr;
}
