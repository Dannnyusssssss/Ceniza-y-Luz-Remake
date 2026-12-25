#pragma once

#include "CoreMinimal.h"
#include "Engine/HitResult.h"

class AActor;
class UWorld;

/**
 * What Ceniza::IsWallAlongGround and Ceniza::FollowGround ask of the world: the walkable surfaces and the solid things of the static
 * world (pawns do not count). One object is kept by whoever asks often, so that the traces reuse their buffer.
 */
class CENIZAYLUZ_API FCenizaGroundTrace
{
public:
	/** The highest walkable static surface under At between HighestZ and LowestZ. */
	bool FindGround(const UWorld& World, const FVector2D& At, double HighestZ, double LowestZ, double& OutZ);

	/**
	 * True if a wall, a block or a rock stands between FromFeet and the point To, for a probe of this radius whose centre is Lift
	 * above the ground. The rises of the ground itself do not count.
	 */
	bool IsWallBetween(const UWorld& World, const FVector& FromFeet, const FVector2D& To, float Radius, float Lift, const AActor* Ignore);

private:
	TArray<FHitResult> Hits;
};
