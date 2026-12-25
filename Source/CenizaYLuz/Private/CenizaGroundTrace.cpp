#include "CenizaGroundTrace.h"

#include "CenizaGroundLine.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

bool FCenizaGroundTrace::FindGround(const UWorld& World, const FVector2D& At, double HighestZ, double LowestZ, double& OutZ)
{
	// Every static body under the point, from the top down. A trace that starts inside one (a wall taller than HighestZ) reports it
	// as penetrating: that is not ground, and what lies beneath it is still found.
	Hits.Reset();
	World.LineTraceMultiByObjectType(Hits, FVector(At.X, At.Y, HighestZ), FVector(At.X, At.Y, LowestZ),
		FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(CenizaGround), false));
	const float WalkableZ = GetDefault<UCharacterMovementComponent>()->GetWalkableFloorZ();
	bool bFound = false;
	for (const FHitResult& Hit : Hits)
	{
		if (!Hit.bStartPenetrating && Hit.ImpactNormal.Z >= WalkableZ && (!bFound || Hit.ImpactPoint.Z > OutZ))
		{
			OutZ = Hit.ImpactPoint.Z;
			bFound = true;
		}
	}
	return bFound;
}

bool FCenizaGroundTrace::IsWallBetween(
	const UWorld& World, const FVector& FromFeet, const FVector2D& To, float Radius, float Lift, const AActor* Ignore)
{
	// Walls and blocks are static world objects: the pawns (the player, the other enemies) do not count.
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CenizaEnemyWall), false, Ignore);
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);
	const FCollisionShape Probe = FCollisionShape::MakeSphere(Radius);
	return Ceniza::IsWallAlongGround(
		FromFeet, To, Lift, [this, &World](const FVector2D& At, double HighestZ, double LowestZ, double& OutZ)
		{ return FindGround(World, At, HighestZ, LowestZ, OutZ); },
		[&World, &Query, &Static, &Probe](const FVector& Start, const FVector& End)
		{ return World.SweepTestByObjectType(Start, End, FQuat::Identity, Static, Probe, Query); });
}
