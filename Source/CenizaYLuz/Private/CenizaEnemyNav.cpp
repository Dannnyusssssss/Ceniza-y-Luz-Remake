#include "AI/Navigation/NavigationTypes.h"
#include "CenizaEnemyActor.h"
#include "CenizaFixedStep.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaEnemyNav, Verbose, All);

using namespace Ceniza;

/*
 * How the body follows the intention of the logic. The logic says where the enemy wants to go (toward the player, around it, away
 * from it) as a straight velocity. When nothing is in the way that is what the character movement does, sliding along what it
 * touches. When a wall or a block stands between the enemy and the player, the engine's path finding gives waypoints around it, and
 * the enemy walks toward the next one at the speed the logic asked for. A path is asked for at most a few times a second, and only
 * while the straight line is blocked.
 */
namespace
{
	/** Seconds between two looks at whether a wall is in the way (and, if so, a new path). Engine plumbing, not game balance. */
	constexpr double RepathInterval = 0.4;
	/** A waypoint counts as reached within this distance (cm), or the body radius if it is larger. */
	constexpr double WaypointTolerance = 60.0;
	/** The probe of the wall test is this fraction of the body radius wide, and starts this high (cm) above the feet to clear the floor. */
	constexpr float ProbeRadiusFactor = 0.8f;
	constexpr float ProbeMinHeight = 50.0f;
} // namespace

void ACenizaEnemy::ClearPath()
{
	PathPoints.Reset();
	PathNext = 0;
	PathTimer = 0.0;
}

void ACenizaEnemy::ApplyVelocity(const FVector2D& PlayerPos)
{
	const FVector2D Move = Logic.GetMoveVelocity();
	const FVector2D Knock = Logic.GetVelocity() - Move;
	const FVector2D Steered = SteerAroundWalls(Move, PlayerPos);
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->Velocity = FVector(Steered.X + Knock.X, Steered.Y + Knock.Y, Movement->Velocity.Z);
}

bool ACenizaEnemy::IsWallBetween(const FVector2D& PlayerPos) const
{
	const FVector Location = GetActorLocation();
	const float Probe = static_cast<float>(Logic.GetParams().Radius) * ProbeRadiusFactor;
	const float Height =
		Location.Z - static_cast<float>(GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) + FMath::Max(Probe + 10.0f, ProbeMinHeight);
	const FVector Start(Location.X, Location.Y, Height);
	const FVector End(PlayerPos.X, PlayerPos.Y, Height);
	// Walls and blocks are static world objects: the pawns (the player, the other enemies) do not count.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(CenizaEnemyWall), false, this);
	return GetWorld()->SweepTestByObjectType(
		Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(Probe), Query);
}

void ACenizaEnemy::RequestPath(const FVector2D& PlayerPos)
{
	PathPoints.Reset();
	PathNext = 0;
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav)
	{
		UE_LOG(LogCenizaEnemyNav, Verbose, TEXT("No navigation system: %s goes straight."), *Logic.GetParams().Name.ToString());
		return;
	}
	const FVector Location = GetActorLocation();
	const float FeetZ = Location.Z - static_cast<float>(GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const FVector Start(Location.X, Location.Y, FeetZ);
	const FVector End(PlayerPos.X, PlayerPos.Y, FeetZ);
	// The NavMesh of this enemy's agent, and a query on it (this constructor also picks the default filter).
	const ANavigationData* Data = Nav->GetNavDataForProps(NavAgent, Start);
	if (!Data)
	{
		UE_LOG(LogCenizaEnemyNav, Verbose, TEXT("%s %d: no NavMesh for its agent, it goes straight."), *Logic.GetParams().Name.ToString(),
			Logic.GetId());
		return;
	}
	FPathFindingQuery Query(this, *Data, Start, End);
	Query.SetAllowPartialPaths(true);
	Query.SetRequireNavigableEndLocation(false);
	const FPathFindingResult Result = Nav->FindPathSync(Query);
	if (!Result.IsSuccessful() || !Result.Path.IsValid())
	{
		UE_LOG(LogCenizaEnemyNav, Verbose, TEXT("%s %d: no path found (agent radius %.0f), it goes straight."),
			*Logic.GetParams().Name.ToString(), Logic.GetId(), NavAgent.AgentRadius);
		return;
	}
	for (const FNavPathPoint& Point : Result.Path->GetPathPoints())
	{
		PathPoints.Add(Point.Location);
	}
	UE_LOG(LogCenizaEnemyNav, Verbose, TEXT("%s %d: path of %d points around an obstacle."), *Logic.GetParams().Name.ToString(),
		Logic.GetId(), PathPoints.Num());
}

FVector2D ACenizaEnemy::SteerAroundWalls(const FVector2D& Wanted, const FVector2D& PlayerPos)
{
	const double Speed = Wanted.Size();
	// Only an enemy that walks toward the player needs a way around: a lunge or a dash goes straight, the rest stand or pace.
	if (!(Speed > UE_DOUBLE_SMALL_NUMBER) || Logic.IsMovementCommitted() || Logic.GetPhase() != EEnemyPhase::Chase)
	{
		if (PathNext < PathPoints.Num())
		{
			ClearPath();
		}
		return Wanted;
	}

	PathTimer -= FixedStepSeconds;
	if (PathTimer <= 0.0)
	{
		PathTimer = RepathInterval;
		if (IsWallBetween(PlayerPos))
		{
			RequestPath(PlayerPos);
		}
		else
		{
			PathPoints.Reset();
			PathNext = 0;
		}
	}

	const FVector Location = GetActorLocation();
	const FVector2D Here(Location.X, Location.Y);
	const double Tolerance = FMath::Max(WaypointTolerance, Logic.GetParams().Radius);
	while (PathNext < PathPoints.Num() && FVector2D::DistSquared(Here, FVector2D(PathPoints[PathNext])) < Tolerance * Tolerance)
	{
		++PathNext;
	}
	if (PathNext >= PathPoints.Num())
	{
		return Wanted;
	}
	return (FVector2D(PathPoints[PathNext]) - Here).GetSafeNormal() * Speed;
}
