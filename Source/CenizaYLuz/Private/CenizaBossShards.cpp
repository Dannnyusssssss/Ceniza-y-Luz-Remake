#include "CenizaBossSubsystem.h"

#include "CenizaEnemyProjectile.h"
#include "CenizaGuardianActor.h"
#include "CenizaGuardianAssets.h"
#include "CenizaPlayerCharacter.h"
#include "CollisionQueryParams.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaShards, Log, All);

using namespace Ceniza;

/*
 * The shards of the boss: the field moves them in a straight line and decides when they reach the player; the walls are the
 * engine's, as with the arrows. They leave the core high and come down to the height of the player.
 */

ACenizaEnemyProjectile* UCenizaBossSubsystem::AcquireShardActor()
{
	for (ACenizaEnemyProjectile* Actor : ShardPool)
	{
		if (Actor && !Actor->IsInUse())
		{
			return Actor;
		}
	}
	if (ShardPool.Num() >= MaxLiveProjectiles)
	{
		return nullptr;
	}
	if (!ShardShape)
	{
		ShardShape = LoadObject<UStaticMesh>(nullptr, CenizaGuardianAssets::ShardMeshPath);
		if (!ShardShape)
		{
			UE_LOG(LogCenizaShards, Error, TEXT("The shard mesh was not found (%s): the shards are invisible."),
				CenizaGuardianAssets::ShardMeshPath);
		}
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACenizaEnemyProjectile* Actor =
		GetWorld()->SpawnActor<ACenizaEnemyProjectile>(ACenizaEnemyProjectile::StaticClass(), FTransform::Identity, Parameters);
	if (Actor)
	{
		Actor->SetShape(ShardShape);
		ShardPool.Add(Actor);
	}
	return Actor;
}

void UCenizaBossSubsystem::PrewarmShards(int32 Count)
{
	// Each one is held while the next is made, or the same would be handed out again.
	for (int32 Index = 0; Index < FMath::Min(Count, MaxLiveProjectiles); ++Index)
	{
		if (ACenizaEnemyProjectile* Actor = AcquireShardActor())
		{
			Actor->Launch(Index, FVector::ZeroVector, FVector2D(1.0, 0.0), 0.0);
		}
	}
	ClearShards();
}

void UCenizaBossSubsystem::ThrowShard(const FProjectileSpawn& Shot)
{
	const int32 Id = Shards.Spawn(Shot);
	if (Id == INDEX_NONE)
	{
		return;
	}
	if (ACenizaEnemyProjectile* Actor = AcquireShardActor())
	{
		const double Ground = Guardian->FloorAt(Shot.Position);
		Actor->Launch(Id, FVector(Shot.Position.X, Shot.Position.Y, Ground + View.ShardLaunchHeight), Shot.Direction, Ground);
	}
}

void UCenizaBossSubsystem::StepShards(ACenizaPlayerCharacter& Character)
{
	if (Shards.Num() > 0)
	{
		const FVector Location = Character.GetActorLocation();
		FProjectileTarget Target;
		Target.Position = FVector2D(Location.X, Location.Y);
		Target.Radius = PlayerRadius;
		Target.bInvulnerable = Character.IsInvulnerable();
		Target.bDodgeWindow = Character.GetDodgeOrigin(Target.DodgeOrigin);
		Contacts.Reset();
		FDodgedAttacks Dodged;
		Shards.Advance(FixedStepSeconds, Target, Contacts, &Dodged);
		for (const uint64 Attack : Dodged)
		{
			Character.NotifyAttackDodged(Attack);
		}
		for (const FProjectileContact& Contact : Contacts)
		{
			Character.TakeBlow(Contact.Damage, Contact.Position, Contact.SourceId);
		}
	}

	const FCollisionObjectQueryParams WorldObjects(ECC_WorldStatic);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CenizaShardWall), false);
	const FGuardianShards& Params = Logic.GetParams().Shards;
	for (ACenizaEnemyProjectile* Actor : ShardPool)
	{
		if (!Actor || !Actor->IsInUse())
		{
			continue;
		}
		const FProjectile* Live =
			Shards.GetProjectiles().FindByPredicate([Actor](const FProjectile& Shard) { return Shard.Id == Actor->GetProjectileId(); });
		if (!Live)
		{
			Actor->Release();
			continue;
		}
		const double Ground = Guardian->FloorAt(Live->Position);
		const double Travelled = (Params.Lifetime - Live->LifeLeft) * Params.Speed;
		const FVector To(Live->Position.X, Live->Position.Y, Ground + GuardianShardHeight(Travelled, View));
		if (GetWorld()->SweepTestByObjectType(Actor->GetLastLocation(), To, FQuat::Identity, WorldObjects,
				FCollisionShape::MakeSphere(static_cast<float>(Live->Radius)), Query))
		{
			Shards.Remove(Live->Id);
			Actor->Release();
			continue;
		}
		Actor->Launch(Live->Id, To, Live->Velocity, Ground);
	}
}

void UCenizaBossSubsystem::ShowShards(double Alpha)
{
	// Drawn between the previous step and the last one; the walls are checked from where the steps left them.
	const double Behind = (1.0 - FMath::Clamp(Alpha, 0.0, 1.0)) * FixedStepSeconds;
	for (const FProjectile& Shard : Shards.GetProjectiles())
	{
		for (ACenizaEnemyProjectile* Actor : ShardPool)
		{
			if (Actor && Actor->GetProjectileId() == Shard.Id)
			{
				const FVector2D At = Shard.Position - Shard.Velocity * Behind;
				Actor->SetActorLocation(FVector(At.X, At.Y, Actor->GetLastLocation().Z));
				break;
			}
		}
	}
}

void UCenizaBossSubsystem::ReleaseShard(int32 ShardId)
{
	for (ACenizaEnemyProjectile* Actor : ShardPool)
	{
		if (Actor && Actor->IsInUse() && Actor->GetProjectileId() == ShardId)
		{
			Actor->Release();
		}
	}
}

void UCenizaBossSubsystem::ClearShards()
{
	Shards.Clear();
	for (ACenizaEnemyProjectile* Actor : ShardPool)
	{
		if (Actor && Actor->IsInUse())
		{
			Actor->Release();
		}
	}
}
