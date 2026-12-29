#include "CenizaArenaSubsystem.h"
#include "CenizaFeedbackSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaZoneSubsystem.h"
#include "GameFramework/CharacterMovementComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaHealth, Log, All);

using namespace Ceniza;

/*
 * The player's health on the game side. The rules are Ceniza::FPlayerHealth (quarters of heart, invulnerability after a hit and while
 * rolling, the push, the defeat); here the blows of the enemies reach it, the result is shown (hurt animation, the face's effort,
 * the collapse) and the arena is told when the player is down. Blows come from the arena director, outside the player's own step,
 * so their events are handled at once.
 */

void ACenizaPlayerCharacter::BindToArena()
{
	ArenaSubsystem = GetWorld()->GetSubsystem<UCenizaArenaSubsystem>();
	if (ArenaSubsystem)
	{
		ArenaSubsystem->StrikeHandler.BindUObject(this, &ACenizaPlayerCharacter::OnEnemyStrike);
		ArenaSubsystem->OnProjectileContact.AddUObject(this, &ACenizaPlayerCharacter::OnProjectileContact);
		ArenaSubsystem->OnAttackDodged.AddUObject(this, &ACenizaPlayerCharacter::NotifyAttackDodged);
	}
}

void ACenizaPlayerCharacter::UnbindFromArena()
{
	if (ArenaSubsystem)
	{
		if (ArenaSubsystem->StrikeHandler.IsBoundToObject(this))
		{
			ArenaSubsystem->StrikeHandler.Unbind();
		}
		ArenaSubsystem->OnProjectileContact.RemoveAll(this);
		ArenaSubsystem->OnAttackDodged.RemoveAll(this);
	}
}

bool ACenizaPlayerCharacter::OnEnemyStrike(int32 EnemyId, const FEnemyStrike& Strike)
{
	const bool bCounted = TakeBlow(Strike.Damage, Strike.From, EnemyId);
	if (!bCounted)
	{
		NotifyAttackDodged(Strike.Attack);
	}
	return bCounted;
}

void ACenizaPlayerCharacter::OnProjectileContact(const FProjectileContact& Contact)
{
	TakeBlow(Contact.Damage, Contact.Position, Contact.SourceId);
}

bool ACenizaPlayerCharacter::TakeBlow(double Quarters, const FVector2D& From, int32 SourceId)
{
	if (!bReady || IsTravelLocked())
	{
		return false;
	}
	const FVector Location = GetActorLocation();
	FPlayerBlow Blow;
	Blow.Quarters = Quarters;
	Blow.From = From;
	Blow.SourceId = SourceId;
	FHurtContext Context;
	Context.PlayerPos = FVector2D(Location.X, Location.Y);
	Context.bReducedDamage = SettingsSubsystem && SettingsSubsystem->GetSettings().DamageTaken == EDamageTaken::Reduced;
	Context.bDodgeInvulnerable = Motion.IsInvulnerable(Tuning.Player);

	SideEvents.Reset();
	const int32 Taken = Health.TakeBlow(Blow, Context, HealthTuning.Params, StepCounter, SideEvents);
	if (Taken <= 0)
	{
		return false;
	}
	HurtTime = 0.0;
	// A blow that lands cuts the Dash where it is.
	EndDashMove(true);
	UE_LOG(LogCenizaHealth, Log, TEXT("Player took %d quarters from %d: %d of %d quarters left."), Taken, SourceId, Health.GetQuarters(),
		Health.GetMaxQuarters());
	// BeginDefeat reuses SideEvents (it lets go of the lock): decide first, act after.
	const bool bDefeated =
		SideEvents.ContainsByPredicate([](const FLogicEvent& Event) { return Event.Type == ELogicEventType::PlayerDefeated; });
	if (bDefeated)
	{
		BeginDefeat();
	}
	return true;
}

void ACenizaPlayerCharacter::BeginDefeat()
{
	UE_LOG(LogCenizaHealth, Log, TEXT("Player defeated."));
	ClearHeldInput();
	bAttackQueued = false;
	bDodgeQueued = false;
	bPulseQueued = false;
	bDashQueued = false;
	ReleaseLock();
	if (ArenaSubsystem)
	{
		ArenaSubsystem->SetPlayerAlive(false);
	}
}

void ACenizaPlayerCharacter::StepHealth()
{
	Health.Advance(FixedStepSeconds);
	HurtTime += FixedStepSeconds;
	if (Health.IsDefeated() && !bDeathScreenSent && Health.GetTimeSinceDefeat() >= HealthTuning.DeathScreenDelay)
	{
		bDeathScreenSent = true;
		UE_LOG(LogCenizaHealth, Log, TEXT("The death screen is due."));
		OnDeathScreenDue.Broadcast();
	}
}

void ACenizaPlayerCharacter::RequestHitStop()
{
	if (!FeedbackSubsystem)
	{
		return;
	}
	FHitStopParams Params;
	Params.Duration = FeedbackSubsystem->GetTuning().HitStop;
	PlayerHitStop.RequestHit(Params, FeedbackSubsystem->IsReduceMotion(), StepCounter);
}

void ACenizaPlayerCharacter::Revive()
{
	Health.Revive();
	bDeathScreenSent = false;
	HurtTime = 1.0e6;
	PlayerHitStop.Cancel();
	Kit.Reset();
	ReleaseLock();
	bAttackQueued = false;
	bDodgeQueued = false;
	bPulseQueued = false;
	bDashQueued = false;
	EndDashMove(true);
	ClearHeldInput();

	// Back where it started, facing the way it did, with nothing held.
	SetActorLocationAndRotation(StartTransform.GetLocation(), StartTransform.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->Velocity = FVector::ZeroVector;
	const double StartYaw = FMath::DegreesToRadians(StartTransform.Rotator().Yaw);
	Motion.Reset(StartYaw);
	AskedVelocity = FVector2D::ZeroVector;
	BodyBlock.Reset();
	LastAppliedYaw = StartTransform.Rotator().Yaw;
	AnimSelector.Reset();
	Face.Reset();
	ShownExpression = -1;
	StepAnimation();
	ApplyAnimationFrame(1.0);
	if (ArenaSubsystem)
	{
		ArenaSubsystem->SetPlayerAlive(true);
	}
	if (ZoneSubsystem)
	{
		ZoneSubsystem->ResetPractice();
	}
	UE_LOG(LogCenizaHealth, Log, TEXT("Player revived with %d quarters."), Health.GetQuarters());
}

#if !UE_BUILD_SHIPPING
void ACenizaPlayerCharacter::DebugDefeat()
{
	// Let any invulnerability run out, then take everything.
	Health.Advance(60.0);
	FPlayerBlow Blow;
	Blow.Quarters = static_cast<double>(Health.GetMaxQuarters());
	Blow.From = FVector2D(GetActorLocation().X - 1.0, GetActorLocation().Y);
	FHurtContext Context;
	Context.PlayerPos = FVector2D(GetActorLocation().X, GetActorLocation().Y);
	SideEvents.Reset();
	if (Health.TakeBlow(Blow, Context, HealthTuning.Params, StepCounter, SideEvents) > 0)
	{
		HurtTime = 0.0;
		const bool bDefeated =
			SideEvents.ContainsByPredicate([](const FLogicEvent& Event) { return Event.Type == ELogicEventType::PlayerDefeated; });
		if (bDefeated)
		{
			BeginDefeat();
		}
	}
}
#endif
