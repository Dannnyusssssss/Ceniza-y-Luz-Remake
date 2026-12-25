#include "CenizaEnemyProjectile.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

ACenizaEnemyProjectile::ACenizaEnemyProjectile()
{
	PrimaryActorTick.bCanEverTick = false;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(false);
	SetActorHiddenInGame(true);
}

void ACenizaEnemyProjectile::SetShape(UStaticMesh* Shape)
{
	Mesh->SetStaticMesh(Shape);
}

void ACenizaEnemyProjectile::Launch(int32 InProjectileId, const FVector& Location, const FVector2D& Direction, double InGroundZ)
{
	ProjectileId = InProjectileId;
	LastLocation = Location;
	GroundZ = InGroundZ;
	const FRotator Facing(
		0.0f, FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Direction.Y), static_cast<float>(Direction.X))), 0.0f);
	SetActorLocationAndRotation(Location, Facing, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorHiddenInGame(false);
}

void ACenizaEnemyProjectile::MoveTo(const FVector2D& Position, double InGroundZ)
{
	LastLocation = FVector(Position.X, Position.Y, InGroundZ + GetFlightHeight());
	GroundZ = InGroundZ;
	SetActorLocation(LastLocation, false, nullptr, ETeleportType::TeleportPhysics);
}

void ACenizaEnemyProjectile::Release()
{
	ProjectileId = INDEX_NONE;
	SetActorHiddenInGame(true);
}
