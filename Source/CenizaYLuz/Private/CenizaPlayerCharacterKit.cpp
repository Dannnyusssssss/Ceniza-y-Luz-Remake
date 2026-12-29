#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaAttackKey.h"
#include "CenizaBossSubsystem.h"
#include "CenizaCatalog.h"
#include "CenizaEnemyActor.h"
#include "CenizaFeedbackSubsystem.h"
#include "CenizaGuardian.h"
#include "CenizaPlayerCharacter.h"
#include "Engine/GameInstance.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaKit, Log, All);

using namespace Ceniza;

/*
 * The character's side of the charges of Light, the perfect dodge and the counter-attack. The rules are Ceniza::FCombatKit;
 * here it is told what is going on around and which attacks were dodged, and a perfect dodge freezes the moment.
 */

void ACenizaPlayerCharacter::LoadKit()
{
	const UGameInstance* Instance = GetGameInstance();
	UCenizaAdventureSubsystem* Adventure = Instance ? Instance->GetSubsystem<UCenizaAdventureSubsystem>() : nullptr;
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	if (!Catalog)
	{
		UE_LOG(LogCenizaKit, Error, TEXT("The catalog could not be read: no charges of Light, perfect dodge or counter-attack."));
		return;
	}
	Kit.SetParams(Catalog->Kit);
	Kit.Reset();
}

void ACenizaPlayerCharacter::StepKit()
{
	FCombatFacts Facts;
	if (ArenaSubsystem)
	{
		ArenaSubsystem->ForEachActiveEnemy(
			[&Facts](ACenizaEnemy& Enemy) { Facts.bEnemyAlerted |= Enemy.GetLogic().IsAlerted() && Enemy.GetLogic().IsAlive(); });
		Facts.bWaveFighting = ArenaSubsystem->IsWaveMode() && ArenaSubsystem->GetRunner().GetPhase() == EWavePhase::Fighting;
	}
	if (BossSubsystem && BossSubsystem->HasBoss())
	{
		const FGuardian& Guardian = BossSubsystem->GetGuardian();
		Facts.bBossFighting = Guardian.IsActive() && Guardian.GetPhase() != EGuardianPhase::Dying;
	}
	Kit.Advance(FixedStepSeconds, Facts);
}

void ACenizaPlayerCharacter::NotifyAttackDodged(uint64 Attack)
{
	if (!bReady || Health.IsDefeated() || IsTravelLocked())
	{
		return;
	}
	SideEvents.Reset();
	if (!Kit.NotifyAttackDodged(Attack, StepCounter, SideEvents))
	{
		return;
	}
	UE_LOG(LogCenizaKit, Log, TEXT("Perfect dodge of an attack of %d: %d charges."), AttackSource(Attack), Kit.GetCharges().Get());
	// The short freeze is motion and a jolt for the eyes: neither "Reduce motion" nor "Reduce flashing" gets it.
	if (FeedbackSubsystem && !FeedbackSubsystem->IsReduceMotion() && !FeedbackSubsystem->IsReduceFlashing())
	{
		FHitStopParams Params;
		Params.Duration = Kit.GetParams().PerfectDodge.HitStop;
		PlayerHitStop.RequestHit(Params, false, StepCounter);
		if (ArenaSubsystem)
		{
			if (ACenizaEnemy* Attacker = ArenaSubsystem->FindEnemy(AttackSource(Attack)))
			{
				Attacker->RequestHitStop(Params, false, ArenaSubsystem->GetStepIndex());
			}
		}
	}
	OnPerfectDodge.Broadcast();
}

#if !UE_BUILD_SHIPPING
void ACenizaPlayerCharacter::DebugSetCharges(int32 Charges)
{
	FPulseCharges& Held = Kit.GetMutableCharges();
	Held.NotifyFoeStruck();
	Held.Refill();
	const int32 Wanted = FMath::Clamp(Charges, 0, Held.GetMax());
	while (Held.Get() > Wanted && Held.SpendForShot())
	{
	}
}

void ACenizaPlayerCharacter::DebugWinCounter()
{
	// A source no enemy has, and a new attack each time so it is rewarded again.
	static uint32 Serial = 0;
	Kit.NotifyDodgeStarted(FVector2D(GetActorLocation()));
	NotifyAttackDodged(MakeAttackKey(MAX_int32, ++Serial));
}
#endif
