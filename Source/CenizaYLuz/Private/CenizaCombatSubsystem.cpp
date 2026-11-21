#include "CenizaCombatSubsystem.h"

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

int32 UCenizaCombatSubsystem::ResolveSwing(const FVector2D& AttackerPos, double FacingYaw, const Ceniza::FComboStepParams& Swing,
	int32 SwingId, int64 Step, TArray<Ceniza::FLogicEvent>& Events)
{
	int32 Hits = 0;
	for (const TWeakObjectPtr<ACenizaDummy>& Weak : Dummies)
	{
		if (ACenizaDummy* Dummy = Weak.Get())
		{
			Hits += Dummy->TryReceiveSwing(AttackerPos, FacingYaw, Swing, SwingId, Step, Events) ? 1 : 0;
		}
	}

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
		Hits += Ceniza::ApplyStrike(Ceniza::MakeStrikeSpec(Swing, AttackerPos, FacingYaw, SwingId), Targets, Rng, Step, Events);
		const UCenizaFeedbackSubsystem* Feedback =
			GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UCenizaFeedbackSubsystem>() : nullptr;
		Ceniza::FHitStopParams HitStopParams;
		HitStopParams.Duration = Feedback ? Feedback->GetTuning().HitStop : 0.0;
		for (int32 Index = EventsBefore; Index < Events.Num(); ++Index)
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
			if (Event.Type == Ceniza::ELogicEventType::EntityDefeated)
			{
				OnEnemyDefeated.Broadcast(Event.TargetId);
			}
			else if (Event.Type == Ceniza::ELogicEventType::SparksDropped)
			{
				UE_LOG(LogCenizaCombat, Log, TEXT("Enemy %d dropped %d sparks (no spark object yet)."), Event.SourceId,
					FMath::RoundToInt(Event.Value));
				OnSparksDropped.Broadcast(Event.SourceId, FMath::RoundToInt(Event.Value));
			}
		}
	}
	return Hits;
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
