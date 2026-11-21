#include "CenizaArenaSubsystem.h"

#include "CenizaEnemyActor.h"
#include "CenizaEnemyAssets.h"
#include "CenizaEnemyProjectile.h"
#include "CollisionQueryParams.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaProjectiles, Log, All);

using namespace Ceniza;

/*
 * The projectiles of the Shooters. The field (Ceniza::FProjectileField) moves them in a straight line and decides when they reach the
 * player or run out of life; the walls are the engine's: each step the path a projectile took is swept against the static world and a
 * hit removes it. The actors only show the ember and are reused (the field holds at most MaxLiveProjectiles).
 */

ACenizaEnemyProjectile* UCenizaArenaSubsystem::AcquireProjectileActor()
{
	for (ACenizaEnemyProjectile* Actor : ProjectilePool)
	{
		if (Actor && !Actor->IsInUse())
		{
			return Actor;
		}
	}
	if (!ProjectileShape)
	{
		ProjectileShape = LoadObject<UStaticMesh>(nullptr, CenizaEnemyAssets::ProjectileMeshPath);
		if (!ProjectileShape)
		{
			UE_LOG(LogCenizaProjectiles, Error, TEXT("The projectile mesh was not found (%s): projectiles are invisible."),
				CenizaEnemyAssets::ProjectileMeshPath);
		}
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACenizaEnemyProjectile* Actor =
		GetWorld()->SpawnActor<ACenizaEnemyProjectile>(ACenizaEnemyProjectile::StaticClass(), FTransform::Identity, Parameters);
	if (Actor)
	{
		Actor->SetShape(ProjectileShape);
		ProjectilePool.Add(Actor);
	}
	return Actor;
}

void UCenizaArenaSubsystem::FireProjectile(const ACenizaEnemy& Source, const FProjectileSpawn& Shot)
{
	const int32 Id = Projectiles.Spawn(Shot);
	if (Id == INDEX_NONE)
	{
		UE_LOG(LogCenizaProjectiles, Log, TEXT("Enemy %d could not fire: too many projectiles in flight."), Shot.SourceId);
		return;
	}
	if (ACenizaEnemyProjectile* Actor = AcquireProjectileActor())
	{
		// The ember comes out of the muzzle bone's height, at the place the logic chose.
		const FVector Muzzle = Source.GetMuzzleLocation();
		Actor->Launch(Id, FVector(Shot.Position.X, Shot.Position.Y, Muzzle.Z), Shot.Direction);
	}
}

void UCenizaArenaSubsystem::StepProjectiles(const FProjectileTarget& Target)
{
	if (Projectiles.Num() == 0 && ProjectilePool.IsEmpty())
	{
		return;
	}
	Contacts.Reset();
	Projectiles.Advance(FixedStepSeconds, Target, Contacts);
	for (const FProjectileContact& Contact : Contacts)
	{
		UE_LOG(LogCenizaProjectiles, Log, TEXT("A projectile of enemy %d reached the player (%.0f quarters of heart)."), Contact.SourceId,
			Contact.Damage);
		OnProjectileContact.Broadcast(Contact);
	}

	// What flew this step: against the walls, then drawn. What is gone from the field is hidden.
	const FCollisionObjectQueryParams WorldObjects(ECC_WorldStatic);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CenizaProjectileWall), false);
	for (ACenizaEnemyProjectile* Actor : ProjectilePool)
	{
		if (!Actor || !Actor->IsInUse())
		{
			continue;
		}
		const FProjectile* Live = nullptr;
		for (const FProjectile& Candidate : Projectiles.GetProjectiles())
		{
			if (Candidate.Id == Actor->GetProjectileId())
			{
				Live = &Candidate;
				break;
			}
		}
		if (!Live)
		{
			Actor->Release();
			continue;
		}
		const FVector From = Actor->GetLastLocation();
		const FVector To(Live->Position.X, Live->Position.Y, From.Z);
		if (GetWorld()->SweepTestByObjectType(
				From, To, FQuat::Identity, WorldObjects, FCollisionShape::MakeSphere(static_cast<float>(Live->Radius)), Query))
		{
			Projectiles.Remove(Live->Id);
			Actor->Release();
			continue;
		}
		Actor->MoveTo(Live->Position);
	}
}

void UCenizaArenaSubsystem::ReleaseAllProjectiles()
{
	for (ACenizaEnemyProjectile* Actor : ProjectilePool)
	{
		if (Actor && Actor->IsInUse())
		{
			Actor->Release();
		}
	}
}
