#include "CenizaZoneSubsystem.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaBossSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaWorld.h"
#include "Engine/World.h"

using namespace Ceniza;

/*
 * What the fight with the boss of a zone means for the adventure. The fight itself is UCenizaBossSubsystem's; here its messages
 * are queued, its sparks scattered and its defeat kept and shown.
 */

void UCenizaZoneSubsystem::StartBoss()
{
	Boss = GetWorld()->GetSubsystem<UCenizaBossSubsystem>();
	ACenizaPlayerCharacter* Character = Hero.Get();
	if (!Boss || !Character)
	{
		return;
	}
	BossGates.Reset();
	Boss->OnMessage.BindUObject(this, &UCenizaZoneSubsystem::OnBossMessage);
	Boss->OnKilled.BindUObject(this, &UCenizaZoneSubsystem::OnBossKilled);
	Boss->OnGone.BindUObject(this, &UCenizaZoneSubsystem::OnBossGone);
	Boss->OnSparks.BindUObject(this, &UCenizaZoneSubsystem::OnBossSparks);
	Boss->Start(*Character, *Catalog, Adventure->GetProgress().IsBossDefeated(BossIds::Guardian), ZoneId);
}

void UCenizaZoneSubsystem::StopBoss()
{
	if (Boss)
	{
		Boss->OnMessage.Unbind();
		Boss->OnKilled.Unbind();
		Boss->OnGone.Unbind();
		Boss->OnSparks.Unbind();
		Boss->Stop();
		Boss = nullptr;
	}
	BossGates.Reset();
}

void UCenizaZoneSubsystem::OnBossMessage(FName Key)
{
	Say(Key);
}

void UCenizaZoneSubsystem::OnBossKilled()
{
	// Kept as soon as its health runs out: leaving while it fades does not bring it back.
	if (Phase == EPhase::Running && DefeatBoss(Adventure->GetProgress(), *Catalog, BossIds::Guardian, BossGates))
	{
		Autosave();
	}
}

void UCenizaZoneSubsystem::OnBossGone()
{
	for (const FName Gate : BossGates)
	{
		OpenGate(Gate, true);
	}
	BossGates.Reset();
	Say(TEXT("World.Guardian.Defeated"));
}

void UCenizaZoneSubsystem::OnBossSparks(const FVector2D& At, int32 Count)
{
	if (Phase == EPhase::Running)
	{
		Sparks.Burst(At, ScaleSparkDrop(Adventure->GetProgress(), *Catalog, Count, SparkCarry), Catalog->Sparks, Rng);
	}
}
