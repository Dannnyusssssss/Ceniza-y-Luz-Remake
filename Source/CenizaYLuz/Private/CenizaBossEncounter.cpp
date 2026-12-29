#include "CenizaBossSubsystem.h"

#include "CenizaArenaSubsystem.h"
#include "CenizaBossSealActor.h"
#include "CenizaCatalog.h"
#include "CenizaGuardianActor.h"
#include "CenizaPlayerCharacter.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaBossEncounter, Log, All);

using namespace Ceniza;

/*
 * The fight around the boss: the barrier behind the player and the enemies it calls. When and where is
 * Ceniza::FGuardianEncounter's to say; here the barrier stands or goes and the arena director brings the enemies.
 */

namespace
{
	/** Seed of the spots of the called enemies: the same fight calls them to the same places. */
	constexpr uint64 SummonSeed = 20261228;
} // namespace

void UCenizaBossSubsystem::StartEncounter(const FGameCatalog& Catalog, const FBossRoomDef& Room, double Floor)
{
	UWorld* World = GetWorld();
	BossHome = Room.Position;
	RoomFloor = Floor;
	const FBox2D Door = FindBossDoor(Catalog, Room);
	Encounter.Setup(Catalog.Encounter, Room.Area, Door, BossId, SummonSeed);
	if (Door.bIsValid)
	{
		Seal = World->SpawnActor<ACenizaBossSeal>(ACenizaBossSeal::StaticClass(), FTransform::Identity);
		if (Seal)
		{
			Seal->Configure(Door, Floor);
		}
	}
	else
	{
		UE_LOG(LogCenizaBossEncounter, Warning, TEXT("No doorway into the room of the boss: it cannot be shut."));
	}
	if (UCenizaArenaSubsystem* Arena = World->GetSubsystem<UCenizaArenaSubsystem>())
	{
		Arena->PrewarmSummons(SummonKinds::Brumilla, Catalog.Encounter.Brumillas);
		Arena->PrewarmSummons(SummonKinds::Acechador, Catalog.Encounter.Acechadores);
	}
}

void UCenizaBossSubsystem::StepEncounter(const ACenizaPlayerCharacter& Character)
{
	UCenizaArenaSubsystem* Arena = GetWorld()->GetSubsystem<UCenizaArenaSubsystem>();
	const FVector Location = Character.GetActorLocation();
	FGuardianEncounterInput In;
	In.PlayerPos = FVector2D(Location.X, Location.Y);
	In.PlayerRadius = PlayerRadius;
	In.bPlayerAlive = !Character.IsDefeated();
	In.SummonsAlive = Arena ? Arena->GetSummonCount() : 0;
	const auto IsClear = [this, Arena](FName Kind, const FVector2D& Spot)
	{ return Arena && Arena->IsSummonSpotClear(Kind, Spot, BossHome, RoomFloor); };
	Encounter.Step(Logic, In, IsClear, StepIndex, StepEvents, EncounterOutput);
	ApplyEncounter();
}

void UCenizaBossSubsystem::ReleaseEncounter()
{
	Encounter.Release(StepIndex, StepEvents, EncounterOutput);
	ApplyEncounter();
}

void UCenizaBossSubsystem::StopEncounter()
{
	const UWorld* World = GetWorld();
	if (World && !World->bIsTearingDown)
	{
		ReleaseEncounter();
		if (Seal)
		{
			Seal->Destroy();
		}
	}
	Seal = nullptr;
}

void UCenizaBossSubsystem::ApplyEncounter()
{
	UCenizaArenaSubsystem* Arena = GetWorld()->GetSubsystem<UCenizaArenaSubsystem>();
	if (Arena)
	{
		if (EncounterOutput.bDismiss)
		{
			Arena->VanishSummons();
		}
		for (const FGuardianSummonOrder& Order : EncounterOutput.Summons)
		{
			const double Floor = Guardian ? Guardian->FloorAt(Order.Position) : RoomFloor;
			Arena->Summon(Order.Kind, FVector(Order.Position.X, Order.Position.Y, Floor), Order.Yaw, Order.HealthFactor);
		}
	}
	EncounterOutput.Reset();
	if (Seal && Seal->IsClosed() != Encounter.IsSealed())
	{
		Seal->SetClosed(Encounter.IsSealed());
		UE_LOG(
			LogCenizaBossEncounter, Log, TEXT("The way into the room of the boss is %s."), Seal->IsClosed() ? TEXT("shut") : TEXT("open"));
		OnSealChanged.Broadcast(Seal->IsClosed());
	}
}

bool UCenizaBossSubsystem::IsSealClosed() const
{
	return Seal && Seal->IsClosed();
}

FBox2D UCenizaBossSubsystem::GetSealArea() const
{
	return IsSealClosed() ? Encounter.GetDoor() : FBox2D(ForceInit);
}

int32 UCenizaBossSubsystem::GetSummonCount() const
{
	const UCenizaArenaSubsystem* Arena = GetWorld()->GetSubsystem<UCenizaArenaSubsystem>();
	return Arena ? Arena->GetSummonCount() : 0;
}

#if !UE_BUILD_SHIPPING
void UCenizaBossSubsystem::DebugLogEncounter() const
{
	/** How far apart the spots of the room are looked at, and from its walls (cm). */
	constexpr double Step = 200.0;
	constexpr double Margin = 100.0;
	UCenizaArenaSubsystem* Arena = GetWorld()->GetSubsystem<UCenizaArenaSubsystem>();
	int32 Spots = 0;
	int32 Clear = 0;
	FString Blocked;
	const FBox2D& Room = Logic.GetRoom();
	for (double X = Room.Min.X + Margin; Arena && X <= Room.Max.X - Margin; X += Step)
	{
		for (double Y = Room.Min.Y + Margin; Y <= Room.Max.Y - Margin; Y += Step)
		{
			++Spots;
			if (Arena->IsSummonSpotClear(SummonKinds::Acechador, FVector2D(X, Y), BossHome, RoomFloor))
			{
				++Clear;
			}
			else if (Blocked.Len() < 400)
			{
				Blocked += FString::Printf(TEXT(" (%.0f,%.0f)"), X, Y);
			}
		}
	}
	UE_LOG(LogCenizaBossEncounter, Display, TEXT("BOSS seal=%d summons=%d walkable=%d/%d blocked:%s"), IsSealClosed() ? 1 : 0,
		GetSummonCount(), Clear, Spots, Blocked.IsEmpty() ? TEXT(" none") : *Blocked);
}
#endif
