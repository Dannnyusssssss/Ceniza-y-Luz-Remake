#include "CenizaArenaSubsystem.h"

#include "CenizaEnemyActor.h"
#include "CenizaEnemyAssets.h"
#include "CenizaEnemyProjectile.h"
#include "CenizaGroundLine.h"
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
		// The ember comes out of the muzzle bone's height, at the place the logic chose, over the ground found there.
		const FVector Muzzle = Source.GetMuzzleLocation();
		const FVector Body = Source.GetActorLocation();
		const double Feet = Body.Z - Source.GetSimpleCollisionHalfHeight();
		const auto FindGround = [this](const FVector2D& At, double HighestZ, double LowestZ, double& OutZ)
		{ return ProjectileGround.FindGround(*GetWorld(), At, HighestZ, LowestZ, OutZ); };
		const double Under = FollowGround(FVector2D(Body.X, Body.Y), Feet, 0.0, FindGround);
		const double AtShot = FollowGround(Shot.Position, Under, FVector2D::Distance(FVector2D(Body.X, Body.Y), Shot.Position), FindGround);
		Actor->Launch(Id, FVector(Shot.Position.X, Shot.Position.Y, AtShot + (Muzzle.Z - Under)), Shot.Direction, AtShot);
	}
}

void UCenizaArenaSubsystem::StepProjectiles(const FProjectileTarget& Target)
{
	if (Projectiles.Num() == 0 && ProjectilePool.IsEmpty())
	{
		return;
	}
	Contacts.Reset();
	FDodgedAttacks Dodged;
	Projectiles.Advance(FixedStepSeconds, Target, Contacts, &Dodged);
	for (const uint64 Attack : Dodged)
	{
		OnAttackDodged.Broadcast(Attack);
	}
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
		// The ember flies at its height over the ground (the logic is flat), so only what stands on the ground stops it.
		const FVector From = Actor->GetLastLocation();
		const double Ground =
			FollowGround(Live->Position, Actor->GetGroundZ(), FVector2D::Distance(FVector2D(From.X, From.Y), Live->Position),
				[this](const FVector2D& At, double HighestZ, double LowestZ, double& OutZ)
				{ return ProjectileGround.FindGround(*GetWorld(), At, HighestZ, LowestZ, OutZ); });
		const FVector To(Live->Position.X, Live->Position.Y, Ground + Actor->GetFlightHeight());
		if (GetWorld()->SweepTestByObjectType(
				From, To, FQuat::Identity, WorldObjects, FCollisionShape::MakeSphere(static_cast<float>(Live->Radius)), Query))
		{
			Projectiles.Remove(Live->Id);
			Actor->Release();
			continue;
		}
		Actor->MoveTo(Live->Position, Ground);
	}
}

void UCenizaArenaSubsystem::GatherPulseTargets(TArray<FPulseTarget>& Out) const
{
	for (const ACenizaEnemy* Enemy : EnemyPool)
	{
		if (Enemy && Enemy->IsActive() && Enemy->GetLogic().IsHittable())
		{
			const FVector Location = Enemy->GetActorLocation();
			Out.Add(
				{Enemy->GetLogic().GetId(), EPulseTargetKind::Enemy, FVector2D(Location.X, Location.Y), Enemy->GetSimpleCollisionRadius()});
		}
	}
	for (const FProjectile& Projectile : Projectiles.GetProjectiles())
	{
		Out.Add({Projectile.Id, EPulseTargetKind::Projectile, Projectile.Position, Projectile.Radius});
	}
}

bool UCenizaArenaSubsystem::CutProjectile(int32 ProjectileId)
{
	if (!Projectiles.Remove(ProjectileId))
	{
		return false;
	}
	for (ACenizaEnemyProjectile* Actor : ProjectilePool)
	{
		if (Actor && Actor->IsInUse() && Actor->GetProjectileId() == ProjectileId)
		{
			Actor->Release();
		}
	}
	return true;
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
