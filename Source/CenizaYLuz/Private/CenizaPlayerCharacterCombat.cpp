#include "CenizaCombatSubsystem.h"
#include "CenizaFeedbackSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaTalisman.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"

using namespace Ceniza;

void ACenizaPlayerCharacter::ResolveSwing()
{
	if (!CombatSubsystem)
	{
		return;
	}
	const FCombo& Combo = Motion.GetCombo();
	const FVector Feet = GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const int32 EventsBefore = Events.Num();
	// The temple of the Blade makes each blow bite harder, and so does the counter-attack of a perfect dodge.
	const int32 SwingId = Combo.GetSwingId();
	FComboStepParams Swing = Combo.GetStepParams(Tuning.Player.Combo);
	Swing.Damage *= BladeDamageFactor * Kit.GetBladeFactor(SwingId);
	int32 Foes = 0;
	CombatSubsystem->ResolveSwing(Feet, Motion.GetYaw(), Swing, SwingId, StepCounter, Events, Kit.IsCounterBlow(SwingId), &Foes);
	if (Foes > 0)
	{
		Kit.NotifyBladeHit(SwingId);
	}

	// A blow that landed gives the camera its small kick.
	for (int32 Index = EventsBefore; Index < Events.Num(); ++Index)
	{
		if (Events[Index].Type == ELogicEventType::HitLanded)
		{
			StartShake();
			RequestHitStop();
			break;
		}
	}
}

bool ACenizaPlayerCharacter::IsMidAttack() const
{
	return IsAttackPlaying(Motion, PulseAge, AnimTuning.Anim.ClipLength[static_cast<int32>(EAnimClip::Pulse)]);
}

void ACenizaPlayerCharacter::StartShake()
{
	if (FeedbackSubsystem)
	{
		// With "Reduce motion" on the shake never starts.
		Shake.Start(FeedbackSubsystem->GetTuning().Shake, FeedbackSubsystem->IsReduceMotion());
	}
}

void ACenizaPlayerCharacter::UpdateShake(float DeltaSeconds)
{
	if (!Shake.IsActive())
	{
		return;
	}
	// The offset is on the camera relative to its arm: Y to the right, Z up. When the shake ends it is back to zero.
	const FVector2D Offset = Shake.Advance(DeltaSeconds);
	Camera->SetRelativeLocation(FVector(0.0, Offset.X, Offset.Y));
}
