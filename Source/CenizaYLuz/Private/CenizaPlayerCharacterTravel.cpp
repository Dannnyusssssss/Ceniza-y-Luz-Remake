#include "CenizaPlayerCharacter.h"

#include "CenizaGroundTrace.h"
#include "CenizaTravelRules.h"
#include "CenizaTravelSubsystem.h"
#include "CenizaZoneSubsystem.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

using namespace Ceniza;

/*
 * The character while a journey between levels has the control: whatever the player presses is left aside, nothing can hurt
 * it, and it walks straight out of the zone (and into the next one) only as far as it can do so without bumping or falling.
 * The camera is not touched: the player goes on looking around with it.
 */

namespace
{
	/** The walk is tried every this far, in cm. */
	constexpr double WalkProbe = 25.0;
} // namespace

bool ACenizaPlayerCharacter::IsTravelLocked() const
{
	return TravelSubsystem && TravelSubsystem->IsTravelling();
}

void ACenizaPlayerCharacter::BeginTravelLock()
{
	EndDashMove(true);
	PlayerHitStop.Cancel();
	ReleaseLock();
	ClearHeldInput();
	bDodgeQueued = false;
	bAttackQueued = false;
	bPulseQueued = false;
	bDashQueued = false;
	ScriptSeconds = 0.0;
	Motion.Reset(Motion.GetYaw());
	GetCharacterMovement()->Velocity.X = 0.0f;
	GetCharacterMovement()->Velocity.Y = 0.0f;
	AskedVelocity = FVector2D::ZeroVector;
}

void ACenizaPlayerCharacter::ScriptWalk(const FVector2D& Heading, double Seconds)
{
	ScriptHeading = Heading.GetSafeNormal();
	ScriptSeconds = ScriptHeading.IsZero() ? 0.0 : FMath::Max(Seconds, 0.0);
	ScriptDistance = ScriptSeconds > 0.0 ? MeasureWalk(ScriptHeading, Tuning.Player.Movement.WalkSpeed * ScriptSeconds) : 0.0;
}

double ACenizaPlayerCharacter::MeasureWalk(const FVector2D& Heading, double Wanted) const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const double StepUp = GetCharacterMovement()->MaxStepHeight;
	const FVector Start = GetActorLocation();
	const double FeetZ = Start.Z - HalfHeight;
	const FVector2D From(Start.X, Start.Y);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(CenizaTravelWalk), false, this);
	const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
	const FCollisionShape Body = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	FCenizaGroundTrace Trace;
	// Where the walk has got to: the ground is followed as it rises and falls, as the body itself will.
	double Floor = FeetZ;
	FVector Last = Start;
	const FVector Lift(0.0, 0.0, StepUp);

	return SafeWalkDistance(Wanted, WalkProbe,
		[&](double Distance)
		{
			const FVector2D At = From + Heading * Distance;
			// Ground under the middle of the body and under its leading edge: never over the end of the world.
			double Ground = 0.0;
			double Ahead = 0.0;
			if (!Trace.FindGround(*World, At, Floor + StepUp, Floor - StepUp, Ground) ||
				!Trace.FindGround(*World, At + Heading * Radius, Ground + StepUp, Ground - StepUp, Ahead))
			{
				return false;
			}
			// Not into a crack or deep water.
			const FVector2D Step = Heading * WalkProbe;
			if (ZoneSubsystem && !ZoneSubsystem->FilterWalk(At - Step, Step).Equals(Step, 1.0))
			{
				return false;
			}
			const FVector Next(At.X, At.Y, Start.Z + (Ground - FeetZ));
			FHitResult Hit;
			if (World->SweepSingleByChannel(
					Hit, Last + Lift, Next + Lift, FQuat::Identity, Capsule->GetCollisionObjectType(), Body, Params, Responses))
			{
				return false;
			}
			Floor = Ground;
			Last = Next;
			return true;
		});
}

void ACenizaPlayerCharacter::StepScriptedWalk(FPlayerIntent& Intent)
{
	if (ScriptSeconds <= 0.0)
	{
		return;
	}
	ScriptSeconds -= FixedStepSeconds;
	const double Speed = Motion.GetVelocity().Size();
	ScriptDistance -= Speed * FixedStepSeconds;
	// Let go in time to come to rest inside what was measured.
	const double Braking = Speed * Speed / (2.0 * FMath::Max(Tuning.Player.Movement.Deceleration, 1.0));
	if (ScriptDistance <= Braking)
	{
		return;
	}
	const FVector2D Forward(FMath::Cos(Rig.Yaw), FMath::Sin(Rig.Yaw));
	const FVector2D Right(-Forward.Y, Forward.X);
	Intent.Move = FVector2D(ScriptHeading | Right, ScriptHeading | Forward);
	Intent.bWalk = true;
}
