#include "CenizaBossSubsystem.h"

#include "CenizaGuardianActor.h"
#include "CenizaHit.h"
#include "CenizaPlayerCharacter.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaBossCombat, Log, All);

using namespace Ceniza;

/* How the Blade, the Pulse, the Dash and the lock reach the boss. */

int32 UCenizaBossSubsystem::ResolveSwing(const FVector& Feet, double Yaw, const FComboStepParams& Swing, int32 SwingId, int64 Step,
	TArray<FLogicEvent>& Events, FIsStrikeBlocked IsBlocked)
{
	if (!Guardian)
	{
		return 0;
	}
	const FVector2D From(Feet.X, Feet.Y);
	const FStrikeSpec Spec = MakeStrikeSpec(Swing, From, Yaw, SwingId);
	TArray<int32, TInlineAllocator<MaxLiveProjectiles>> Cut;
	CutProjectiles(Spec, Shards, Cut, IsBlocked);
	for (const int32 ShardId : Cut)
	{
		ReleaseShard(ShardId);
	}

	const FVector2D At = Logic.GetPosition();
	const double Radius = Logic.GetParams().Radius;
	if (!Logic.IsHittable() || !IsInStrikeZone(From, Yaw, At, Radius, Spec.Range, Spec.HalfArc) ||
		!IsStrikeLineClear(From, At, Radius, IsBlocked))
	{
		return 0;
	}
	const int32 Before = Events.Num();
	const bool bHurt = Logic.ReceiveHit(SwingId, Spec.Damage, Rng, Step, Events) > 0.0;
	React(Events, Before);
	return bHurt ? 1 : 0;
}

bool UCenizaBossSubsystem::ResolveShot(int32 ShotId, double Damage, int64 Step, TArray<FLogicEvent>& Events)
{
	if (!Guardian)
	{
		return false;
	}
	const int32 Before = Events.Num();
	const bool bHurt = Logic.ReceiveHit(ShotId, Damage, Rng, Step, Events) > 0.0;
	React(Events, Before);
	return bHurt;
}

void UCenizaBossSubsystem::NotifyDash(const FVector2D& From, const FVector2D& To, int64 Step, TArray<FLogicEvent>& Events)
{
	if (!Guardian)
	{
		return;
	}
	const int32 Before = Events.Num();
	const ACenizaPlayerCharacter* Character = Hero.Get();
	Logic.NotifyDash(From, To, Step, Events, Character ? Character->GetBreakBonus() : FGuardianBreakBonus());
	React(Events, Before);
}

void UCenizaBossSubsystem::GatherPulseTargets(TArray<FPulseTarget>& Out) const
{
	if (!Guardian)
	{
		return;
	}
	if (Logic.IsActive() && Logic.GetPhase() != EGuardianPhase::Dying)
	{
		Out.Add({BossId, EPulseTargetKind::Boss, Logic.GetPosition(), Logic.GetParams().Radius});
	}
	for (const FProjectile& Shard : Shards.GetProjectiles())
	{
		Out.Add({ShardTargetBase + Shard.Id, EPulseTargetKind::Projectile, Shard.Position, Shard.Radius});
	}
}

bool UCenizaBossSubsystem::CutShard(int32 TargetId)
{
	const int32 ShardId = TargetId - ShardTargetBase;
	if (ShardId < 0 || !Shards.Remove(ShardId))
	{
		return false;
	}
	ReleaseShard(ShardId);
	return true;
}

void UCenizaBossSubsystem::GatherLockCandidates(TArray<FLockCandidate>& Out) const
{
	if (Guardian && Logic.IsActive() && Logic.GetPhase() != EGuardianPhase::Dying)
	{
		Out.Add({BossId, Logic.GetPosition(), true});
	}
}

bool UCenizaBossSubsystem::GetLockSpot(int32 TargetId, FVector& OutMark, FName& OutNameKey) const
{
	if (TargetId != BossId || !Guardian || !Logic.IsActive() || Logic.GetPhase() == EGuardianPhase::Dying)
	{
		return false;
	}
	const FVector Location = Guardian->GetActorLocation();
	const FVector2D At(Location.X, Location.Y);
	OutMark = FVector(At.X, At.Y, Guardian->FloorAt(At) + View.LockMarkHeight);
	OutNameKey = TEXT("Boss.Guardian.Name");
	return true;
}

bool UCenizaBossSubsystem::GetBody(FSolidCircle& Out) const
{
	if (!Guardian || Logic.GetPhase() == EGuardianPhase::Dying || Logic.GetPhase() == EGuardianPhase::Defeated)
	{
		return false;
	}
	Out.Centre = Logic.GetPosition();
	Out.Radius = Logic.GetParams().Radius;
	return true;
}

#if !UE_BUILD_SHIPPING
void UCenizaBossSubsystem::DebugLogState() const
{
	if (!Guardian)
	{
		UE_LOG(LogCenizaBossCombat, Display, TEXT("BOSS none."));
		return;
	}
	UE_LOG(LogCenizaBossCombat, Display,
		TEXT("BOSS phase=%d attack=%d stage=%d health=%.0f armored=%d at=(%.0f,%.0f) yaw=%.0f shards=%d marks=%d armor=%d clip=%d t=%.2f"),
		static_cast<int32>(Logic.GetPhase()), static_cast<int32>(Logic.GetAttack()), Logic.GetStage(), Logic.GetHealth(),
		Logic.IsArmored() ? 1 : 0, Logic.GetPosition().X, Logic.GetPosition().Y, FMath::RadiansToDegrees(Logic.GetYaw()), Shards.Num(),
		Guardian->GetVisibleMarkCount(), Guardian->IsArmorVisible() ? 1 : 0, static_cast<int32>(Animator.GetClip()),
		Animator.GetPose().Layers[0].Time);
	DebugLogEncounter();
}

double UCenizaBossSubsystem::DebugDamage(double Points)
{
	// Each one is a different shot.
	return ResolveShot(--DebugHitId - ShardTargetBase, Points, StepIndex, StepEvents) ? Points : 0.0;
}
#endif
