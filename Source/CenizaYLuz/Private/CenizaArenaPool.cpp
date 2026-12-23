#include "CenizaArenaSubsystem.h"

#include "CenizaCombatSubsystem.h"
#include "CenizaEnemyActor.h"
#include "Engine/World.h"

using namespace Ceniza;

namespace
{
	/** The waves are numbered 1 to this at most (CenizaEnemyData checks it). */
	constexpr int32 MaxWaveNumber = 99;
} // namespace

/*
 * The pool of enemy bodies and what the rest of the game asks about them (who is in play, who the lock-on can pick). Actors are made
 * when the arena starts (one per enemy the biggest wave needs) and reused after that.
 */

ACenizaEnemy* UCenizaArenaSubsystem::CreateEnemy(FName Kind)
{
	const FCenizaEnemyDef* Def = Data.FindEnemy(Kind);
	if (!Def)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACenizaEnemy* Enemy = GetWorld()->SpawnActor<ACenizaEnemy>(ACenizaEnemy::StaticClass(), FTransform::Identity, Parameters);
	if (!Enemy)
	{
		return nullptr;
	}
	if (!Enemy->Configure(*Def, Data.Rules, AnimFade))
	{
		Enemy->Destroy();
		return nullptr;
	}
	// Waiting in the pool: hidden, no collision and nothing ticking.
	Enemy->Deactivate();
	EnemyPool.Add(Enemy);
	if (Combat)
	{
		Combat->RegisterEnemy(Enemy);
	}
	return Enemy;
}

ACenizaEnemy* UCenizaArenaSubsystem::AcquireEnemy(FName Kind)
{
	for (ACenizaEnemy* Enemy : EnemyPool)
	{
		if (Enemy && !Enemy->IsActive() && Enemy->GetKind() == Kind)
		{
			return Enemy;
		}
	}
	return CreateEnemy(Kind);
}

void UCenizaArenaSubsystem::Prewarm()
{
	// As many bodies of each kind as the biggest wave needs, so no actor is created while fighting.
	TMap<FName, int32> Most;
	for (int32 Wave = 1; Wave <= MaxWaveNumber; ++Wave)
	{
		TMap<FName, int32> InWave;
		for (const FWaveGroup& Group : Data.Waves)
		{
			if (Group.Wave == Wave)
			{
				InWave.FindOrAdd(Group.Kind) += Group.Count;
			}
		}
		for (const TPair<FName, int32>& Pair : InWave)
		{
			int32& Best = Most.FindOrAdd(Pair.Key);
			Best = FMath::Max(Best, Pair.Value);
		}
	}
	for (const TPair<FName, int32>& Pair : Most)
	{
		int32 Have = 0;
		for (const ACenizaEnemy* Enemy : EnemyPool)
		{
			Have += (Enemy && Enemy->GetKind() == Pair.Key) ? 1 : 0;
		}
		for (; Have < Pair.Value; ++Have)
		{
			if (!CreateEnemy(Pair.Key))
			{
				break;
			}
		}
	}
}

void UCenizaArenaSubsystem::GatherLockCandidates(TArray<FLockCandidate>& Out) const
{
	Out.Reset();
	for (const ACenizaEnemy* Enemy : EnemyPool)
	{
		if (Enemy && Enemy->IsActive())
		{
			FLockCandidate Candidate;
			Candidate.Id = Enemy->GetLogic().GetId();
			Candidate.Position = Enemy->GetLogic().GetPosition();
			Candidate.bTargetable = Enemy->GetLogic().IsHittable();
			Out.Add(Candidate);
		}
	}
}

ACenizaEnemy* UCenizaArenaSubsystem::FindEnemy(int32 EnemyId) const
{
	for (ACenizaEnemy* Enemy : EnemyPool)
	{
		if (Enemy && Enemy->IsActive() && Enemy->GetLogic().GetId() == EnemyId)
		{
			return Enemy;
		}
	}
	return nullptr;
}

int32 UCenizaArenaSubsystem::GetActiveEnemyCount() const
{
	int32 Count = 0;
	for (const ACenizaEnemy* Enemy : EnemyPool)
	{
		Count += (Enemy && Enemy->IsActive()) ? 1 : 0;
	}
	return Count;
}

void UCenizaArenaSubsystem::ForEachActiveEnemy(TFunctionRef<void(ACenizaEnemy&)> Visitor) const
{
	for (ACenizaEnemy* Enemy : EnemyPool)
	{
		if (Enemy && Enemy->IsActive())
		{
			Visitor(*Enemy);
		}
	}
}

#if !UE_BUILD_SHIPPING
int32 UCenizaArenaSubsystem::DebugDefeatAll()
{
	int32 Count = 0;
	TArray<FLogicEvent> Reported;
	// Each defeat is a swing of its own (the swing id is how an enemy knows a blow was already counted).
	static int32 DebugSwing = -1000;
	for (ACenizaEnemy* Enemy : EnemyPool)
	{
		if (!Enemy || !Enemy->IsActive() || !Enemy->GetLogic().IsHittable())
		{
			continue;
		}
		FEnemy& Logic = Enemy->GetLogic();
		const FVector2D From = Logic.GetPosition() - FVector2D(1.0, 0.0);
		if (Logic.ReceiveHit(--DebugSwing, 1.0e6, From, Rng, StepIndex, Reported) > 0.0)
		{
			++Count;
		}
	}
	for (const FLogicEvent& Event : Reported)
	{
		if (Event.Type == ELogicEventType::EntityDefeated)
		{
			HandleDefeated(Event.TargetId);
		}
		else if (Event.Type == ELogicEventType::SparksDropped && Combat)
		{
			// As a blow would: whoever scatters the sparks hears about them.
			Combat->OnSparksDropped.Broadcast(Event.SourceId, FMath::RoundToInt(Event.Value));
		}
	}
	return Count;
}
#endif
