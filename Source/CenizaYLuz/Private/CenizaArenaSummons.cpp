#include "CenizaArenaSubsystem.h"

#include "CenizaEnemyActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaSummons, Log, All);

using namespace Ceniza;

/*
 * The enemies a boss calls in a zone. They are enemies like the others (the same pool, the same steps and attack turns), marked so
 * the closed room of the boss is theirs too and they leave nothing behind. When and where is Ceniza::FGuardianEncounter's to say.
 */

void UCenizaArenaSubsystem::PrewarmSummons(FName Kind, int32 Count)
{
	if (!bRoaming)
	{
		return;
	}
	int32 Free = 0;
	for (const ACenizaEnemy* Enemy : EnemyPool)
	{
		Free += (Enemy && !Enemy->IsActive() && Enemy->GetKind() == Kind) ? 1 : 0;
	}
	for (; Free < Count; ++Free)
	{
		if (!CreateEnemy(Kind))
		{
			break;
		}
	}
}

bool UCenizaArenaSubsystem::IsSummonSpotClear(FName Kind, const FVector2D& Spot, const FVector2D& From, double FeetZ)
{
	// Any body of the kind knows the floor its own size walks on.
	const ACenizaEnemy* Body = bRoaming ? AcquireEnemy(Kind) : nullptr;
	return Body && Body->CanStandAt(Spot, From, FeetZ);
}

bool UCenizaArenaSubsystem::Summon(FName Kind, const FVector& GroundLocation, double YawRadians, double HealthFactor)
{
	ACenizaEnemy* Enemy = bRunning && bRoaming ? AcquireEnemy(Kind) : nullptr;
	if (!Enemy)
	{
		UE_LOG(LogCenizaSummons, Warning, TEXT("A called %s could not appear."), *Kind.ToString());
		return false;
	}
	Enemy->Activate(NextEnemyId++, GroundLocation, YawRadians, HealthFactor, false);
	Enemy->GetLogic().MarkSummoned();
	UE_LOG(LogCenizaSummons, Log, TEXT("%s %d called to (%.0f,%.0f)."), *Kind.ToString(), Enemy->GetLogic().GetId(), GroundLocation.X,
		GroundLocation.Y);
	return true;
}

void UCenizaArenaSubsystem::VanishSummons()
{
	for (ACenizaEnemy* Enemy : EnemyPool)
	{
		if (Enemy && Enemy->IsActive() && Enemy->GetLogic().IsSummoned())
		{
			Enemy->Vanish();
		}
	}
}

int32 UCenizaArenaSubsystem::GetSummonCount() const
{
	int32 Count = 0;
	for (const ACenizaEnemy* Enemy : EnemyPool)
	{
		Count += (Enemy && Enemy->IsActive() && Enemy->GetLogic().IsSummoned() && Enemy->GetLogic().IsAlive()) ? 1 : 0;
	}
	return Count;
}
