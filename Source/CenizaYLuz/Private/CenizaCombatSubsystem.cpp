#include "CenizaCombatSubsystem.h"

#include "CenizaBossSubsystem.h"
#include "CenizaDummy.h"
#include "CenizaEnemyActor.h"
#include "CenizaFeedbackSubsystem.h"
#include "Engine/GameInstance.h"
#include "CenizaPlayerStrike.h"
#include "CenizaRng.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaCombat, Log, All);

void UCenizaCombatSubsystem::RegisterDummy(ACenizaDummy* Dummy)
{
	if (Dummy)
	{
		Dummies.AddUnique(Dummy);
	}
}

void UCenizaCombatSubsystem::UnregisterDummy(ACenizaDummy* Dummy)
{
	Dummies.RemoveSingleSwap(Dummy);
}

void UCenizaCombatSubsystem::RegisterEnemy(ACenizaEnemy* Enemy)
{
	if (Enemy)
	{
		Enemies.AddUnique(Enemy);
	}
}

void UCenizaCombatSubsystem::UnregisterEnemy(ACenizaEnemy* Enemy)
{
	Enemies.RemoveSingleSwap(Enemy);
}

bool UCenizaCombatSubsystem::IsLineBlocked(const FVector& AttackerFeet, const FVector2D& To)
{
	// Only the static world covers: neither the target, the attacker nor the other enemies. The line follows the ground.
	return BladeTrace.IsWallBetween(*GetWorld(), AttackerFeet, To, BladeLineRadius, BladeLineHeight, nullptr);
}

bool UCenizaCombatSubsystem::IsBlowCovered(const FVector& AttackerFeet, const FVector2D& TargetPos, double TargetRadius)
{
	return !Ceniza::IsStrikeLineClear(FVector2D(AttackerFeet.X, AttackerFeet.Y), TargetPos, TargetRadius,
		[this, &AttackerFeet](const FVector2D& To) { return IsLineBlocked(AttackerFeet, To); });
}

int32 UCenizaCombatSubsystem::ResolveSwing(const FVector& AttackerFeet, double FacingYaw, const Ceniza::FComboStepParams& Swing,
	int32 SwingId, int64 Step, TArray<Ceniza::FLogicEvent>& Events, bool bCounter, int32* OutFoesHurt)
{
	const FVector2D AttackerPos(AttackerFeet.X, AttackerFeet.Y);
	const auto IsBlocked = [this, &AttackerFeet](const FVector2D& To) { return IsLineBlocked(AttackerFeet, To); };
	int32 Hits = 0;
	for (const TWeakObjectPtr<ACenizaDummy>& Weak : Dummies)
	{
		if (ACenizaDummy* Dummy = Weak.Get())
		{
			Hits += Dummy->TryReceiveSwing(AttackerPos, FacingYaw, Swing, SwingId, Step, Events, IsBlocked) ? 1 : 0;
		}
	}

	const int32 DummyHits = Hits;
	// The enemies in play take the blow through the same pure rules (zone, once per swing, push, defeat).
	Targets.Reset();
	for (const TWeakObjectPtr<ACenizaEnemy>& Weak : Enemies)
	{
		if (ACenizaEnemy* Enemy = Weak.Get())
		{
			if (Enemy->IsActive())
			{
				Targets.Add(&Enemy->GetLogic());
			}
		}
	}
	if (!Targets.IsEmpty())
	{
		const int32 EventsBefore = Events.Num();
		// The enemies' rolls (sparks) are not part of any fixed sequence: the blow has its own generator, seeded by the swing.
		Ceniza::FRng Rng(static_cast<uint64>(SwingId) * 2654435761ull + static_cast<uint64>(Step));
		Ceniza::FStrikeSpec Spec = Ceniza::MakeStrikeSpec(Swing, AttackerPos, FacingYaw, SwingId);
		Spec.bCounter = bCounter;
		Hits += Ceniza::ApplyStrike(Spec, Targets, Rng, Step, Events, IsBlocked);
		ReactToBlows(Events, EventsBefore, Step);
	}
	// The boss goes after the enemies: its events are its own to answer.
	if (UCenizaBossSubsystem* Boss = GetWorld()->GetSubsystem<UCenizaBossSubsystem>())
	{
		Hits += Boss->ResolveSwing(AttackerFeet, FacingYaw, Swing, SwingId, Step, Events, IsBlocked);
	}
	if (OutFoesHurt)
	{
		*OutFoesHurt = Hits - DummyHits;
	}
	return Hits;
}

bool UCenizaCombatSubsystem::ResolveShot(
	int32 EnemyId, int32 ShotId, double Damage, const FVector2D& From, int64 Step, TArray<Ceniza::FLogicEvent>& Events)
{
	for (const TWeakObjectPtr<ACenizaEnemy>& Weak : Enemies)
	{
		ACenizaEnemy* Enemy = Weak.Get();
		if (Enemy && Enemy->IsActive() && Enemy->GetLogic().GetId() == EnemyId)
		{
			const int32 EventsBefore = Events.Num();
			// The sparks of this defeat: their own generator, seeded by the shot.
			Ceniza::FRng Rng(static_cast<uint64>(-static_cast<int64>(ShotId)) * 2654435761ull + static_cast<uint64>(Step));
			const bool bHurt = Enemy->GetLogic().ReceivePulse(ShotId, Damage, From, Rng, Step, Events) > 0.0;
			ReactToBlows(Events, EventsBefore, Step);
			return bHurt;
		}
	}
	return false;
}

void UCenizaCombatSubsystem::ReactToBlows(const TArray<Ceniza::FLogicEvent>& Events, int32 FirstEvent, int64 Step)
{
	const UCenizaFeedbackSubsystem* Feedback =
		GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UCenizaFeedbackSubsystem>() : nullptr;
	Ceniza::FHitStopParams HitStopParams;
	HitStopParams.Duration = Feedback ? Feedback->GetTuning().HitStop : 0.0;
	for (int32 Index = FirstEvent; Index < Events.Num(); ++Index)
	{
		const Ceniza::FLogicEvent& Event = Events[Index];
		if (Event.Type == Ceniza::ELogicEventType::HitLanded && Feedback)
		{
			// The enemy that took the blow freezes for an instant; the others go on.
			for (const TWeakObjectPtr<ACenizaEnemy>& Weak : Enemies)
			{
				if (ACenizaEnemy* Hit = Weak.Get(); Hit && Hit->IsActive() && Hit->GetLogic().GetId() == Event.TargetId)
				{
					Hit->RequestHitStop(HitStopParams, Feedback->IsReduceMotion(), Step);
				}
			}
		}
		if (Event.Type == Ceniza::ELogicEventType::PulseResisted)
		{
			for (const TWeakObjectPtr<ACenizaEnemy>& Weak : Enemies)
			{
				if (const ACenizaEnemy* Hit = Weak.Get(); Hit && Hit->IsActive() && Hit->GetLogic().GetId() == Event.TargetId)
				{
					OnPulseResisted.Broadcast(Event.TargetId, Hit->GetActorLocation());
				}
			}
		}
		if (Event.Type == Ceniza::ELogicEventType::EntityDefeated)
		{
			OnEnemyDefeated.Broadcast(Event.TargetId);
		}
		else if (Event.Type == Ceniza::ELogicEventType::SparksDropped)
		{
			UE_LOG(LogCenizaCombat, Log, TEXT("Enemy %d dropped %d sparks."), Event.SourceId, FMath::RoundToInt(Event.Value));
			OnSparksDropped.Broadcast(Event.SourceId, FMath::RoundToInt(Event.Value));
		}
	}
}

ACenizaDummy* UCenizaCombatSubsystem::GetFirstDummy() const
{
	for (const TWeakObjectPtr<ACenizaDummy>& Weak : Dummies)
	{
		if (ACenizaDummy* Dummy = Weak.Get())
		{
			return Dummy;
		}
	}
	return nullptr;
}
