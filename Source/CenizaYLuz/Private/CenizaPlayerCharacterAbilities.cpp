#include "CenizaArenaSubsystem.h"
#include "CenizaMovement.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaZoneSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

using namespace Ceniza;

/*
 * The character's side of the abilities and the cracks. The zone holds the rules and the world around them; here the body
 * answers: it faces the shot, it is carried by the Dash and it is put back on the safe edge. The camera is only read.
 */

namespace
{
	/** The capsule is placed this far above the ground it was measured on. */
	constexpr double GroundClearance = 2.0;
} // namespace

void ACenizaPlayerCharacter::StepAbility(bool bPulse, bool bDash)
{
	if (!ZoneSubsystem)
	{
		return;
	}
	const FVector Location = GetActorLocation();
	FAbilityIntent Intent;
	Intent.bPulse = bPulse;
	Intent.bDash = bDash;
	Intent.Push = CameraRelativeDirection(MoveInput, Rig.Yaw);
	Intent.FacingYaw = Motion.GetYaw();
	Intent.ViewYaw = Rig.Yaw;
	FVector2D Locked = FVector2D::ZeroVector;
	FVector Spot = FVector::ZeroVector;
	FName SpotName;
	if (GetLockedSpot(Spot, SpotName))
	{
		Locked = FVector2D(Spot.X, Spot.Y);
		Intent.Locked = &Locked;
	}
	Intent.bFree = !Health.IsDefeated() && !Motion.GetDodge().IsDodging() &&
				   Health.GetKnockbackVelocity(HealthTuning.Params).IsNearlyZero() && !GetCharacterMovement()->IsFalling();
	Intent.DamageFactor = BladeDamageFactor;
	Intent.Charges = &Kit.GetMutableCharges();

	const FAbilityStart Start = ZoneSubsystem->StepAbilities(Intent, StepCounter);
	if (Start.bPulse || Start.bDash)
	{
		Motion.Interrupt(Start.Yaw);
	}
	if (Start.bPulse)
	{
		PulseAge = 0.0;
	}
	if (Start.bDash)
	{
		StartDashMove(Start.DashFrom, Start.DashTo);
	}
	if (bDashMoving)
	{
		// The body follows the rules step by step; ShowDash draws between the steps.
		ShowDash(1.0);
		if (!ZoneSubsystem->GetAbilities().IsDashing())
		{
			EndDashMove(false);
		}
	}
}

void ACenizaPlayerCharacter::StartDashMove(const FVector2D& From, const FVector2D& To)
{
	const double HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Location = GetActorLocation();
	DashFrom = FVector(From.X, From.Y, Location.Z);
	DashTo = FVector(To.X, To.Y, ZoneSubsystem->GroundHeight(To, Location.Z - HalfHeight) + HalfHeight + GroundClearance);
	bDashMoving = true;
	// Over a crack there is no floor: the walking physics stays out until the other side.
	GetCharacterMovement()->SetMovementMode(MOVE_None);
	GetCharacterMovement()->Velocity = FVector::ZeroVector;
	BodyBlock.Reset();
}

void ACenizaPlayerCharacter::ShowDash(double Alpha)
{
	if (!bDashMoving || !ZoneSubsystem)
	{
		return;
	}
	const FDash& Dash = ZoneSubsystem->GetAbilities().GetDash();
	const FVector2D At = FMath::Lerp(Dash.GetPreviousPosition(), Dash.GetPosition(), FMath::Clamp(Alpha, 0.0, 1.0));
	const double Length = FVector::Dist2D(DashFrom, DashTo);
	const double Done =
		Length > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(FVector2D::Distance(FVector2D(DashFrom), At) / Length, 0.0, 1.0) : 1.0;
	SetActorLocation(FVector(At.X, At.Y, FMath::Lerp(DashFrom.Z, DashTo.Z, Done)), false, nullptr, ETeleportType::TeleportPhysics);
}

void ACenizaPlayerCharacter::EndDashMove(bool bCancel)
{
	if (!bDashMoving)
	{
		return;
	}
	bDashMoving = false;
	if (bCancel && ZoneSubsystem)
	{
		ZoneSubsystem->InterruptDash();
	}
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}

bool ACenizaPlayerCharacter::StepCrackGuard()
{
	if (!ZoneSubsystem)
	{
		return false;
	}
	const FVector Location = GetActorLocation();
	FVector2D Return;
	if (!ZoneSubsystem->GuardCrack(FVector2D(Location.X, Location.Y), Return))
	{
		return false;
	}
	const double HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	// The edge is at the height of the ground around it, not of wherever the body had sunk to.
	const double Ground = ZoneSubsystem->GroundHeight(Return, Location.Z);
	SetActorLocation(FVector(Return.X, Return.Y, Ground + HalfHeight + GroundClearance), false, nullptr, ETeleportType::TeleportPhysics);
	Motion.Interrupt(Motion.GetYaw());
	BodyBlock.Reset();
	return true;
}
