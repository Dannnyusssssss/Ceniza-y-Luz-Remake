#include "CenizaCombatSubsystem.h"
#include "CenizaFeedbackSubsystem.h"
#include "CenizaPlayerCharacter.h"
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
	// The temple of the Blade makes each blow bite harder.
	FComboStepParams Swing = Combo.GetStepParams(Tuning.Player.Combo);
	Swing.Damage *= BladeDamageFactor;
	CombatSubsystem->ResolveSwing(Feet, Motion.GetYaw(), Swing, Combo.GetSwingId(), StepCounter, Events);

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
