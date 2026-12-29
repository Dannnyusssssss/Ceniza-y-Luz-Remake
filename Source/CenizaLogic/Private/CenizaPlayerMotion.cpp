#include "CenizaPlayerMotion.h"

#include "CenizaFixedStep.h"

namespace Ceniza
{
	namespace
	{
		/** Tolerance when comparing times built by adding many 1/60 s steps. */
		constexpr double PlayerMotionTimeEpsilon = 1e-9;
	} // namespace

	void FPlayerMotion::Reset(double InYaw)
	{
		Movement = FMovementState();
		Movement.Yaw = WrapAngle(InYaw);
		PreviousYaw = Movement.Yaw;
		Velocity = FVector2D::ZeroVector;
		Dodge.Reset();
		Combo.Reset();
		DodgeBufferAge = 0.0;
		bDodgeBuffered = false;
	}

	void FPlayerMotion::Interrupt(double InYaw)
	{
		if (Combo.IsBusy())
		{
			Combo.CancelForDodge();
		}
		bDodgeBuffered = false;
		Movement.Velocity = FVector2D::ZeroVector;
		Movement.Yaw = WrapAngle(InYaw);
		PreviousYaw = Movement.Yaw;
		Velocity = FVector2D::ZeroVector;
	}

	bool FPlayerMotion::TryBufferedDodge(const FVector2D& Wanted, const FPlayerParams& Params, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		if (Dodge.GetPhase() != EDodgePhase::Ready)
		{
			return false;
		}
		const bool bCombo = Combo.IsBusy();
		if (bCombo && !Combo.CanCancelIntoDodge(Params.Combo))
		{
			return false;
		}
		if (!Dodge.TryStart(Wanted, StepIndex, Events))
		{
			return false;
		}
		if (bCombo)
		{
			Combo.CancelForDodge();
		}
		Movement.Yaw = FMath::Atan2(Dodge.GetDirection().Y, Dodge.GetDirection().X);
		return true;
	}

	void FPlayerMotion::Step(
		const FPlayerIntent& Intent, double CameraYaw, const FPlayerParams& Params, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		PreviousYaw = Movement.Yaw;
		const double Dt = FixedStepSeconds;

		const FVector2D Direction = CameraRelativeDirection(Intent.Move, CameraYaw);
		const bool bHasInput = !Direction.IsNearlyZero();

		if (Intent.bDodge)
		{
			bDodgeBuffered = true;
			DodgeBufferAge = 0.0;
		}
		if (Intent.bAttack)
		{
			Combo.Press();
		}
		Combo.SetHeld(Intent.bAttackHeld);

		if (bDodgeBuffered)
		{
			// Dodge toward where the player pushes or, with no direction, toward where the character faces.
			const FVector2D Facing(FMath::Cos(Movement.Yaw), FMath::Sin(Movement.Yaw));
			if (TryBufferedDodge(bHasInput ? Direction : Facing, Params, StepIndex, Events))
			{
				bDodgeBuffered = false;
			}
		}
		Dodge.Advance(Dt, Params.Dodge, StepIndex, Events);

		const int32 SwingBefore = Combo.GetSwingId();
		Combo.Advance(Dt, Params.Combo, !Dodge.IsDodging(), StepIndex, Events);
		if (Combo.GetSwingId() != SwingBefore && bHasInput)
		{
			// A new swing turns toward where the player pushes.
			Movement.Yaw = FMath::Atan2(Direction.Y, Direction.X);
		}
		if (Combo.GetSwingId() != SwingBefore && Intent.bFaceTarget)
		{
			// With a target held it turns toward the target instead.
			Movement.Yaw = WrapAngle(Intent.TargetYaw);
		}

		if (bDodgeBuffered)
		{
			DodgeBufferAge += Dt;
			if (DodgeBufferAge > Params.DodgeInputBuffer + PlayerMotionTimeEpsilon)
			{
				bDodgeBuffered = false;
			}
		}

		if (Dodge.IsDodging())
		{
			Movement.Velocity = Dodge.GetDirection() * Dodge.GetSpeed(Params.Dodge);
			Velocity = Movement.Velocity;
			return;
		}

		FMovementIntent MoveIntent;
		MoveIntent.Move = Intent.Move;
		MoveIntent.bWalk = Intent.bWalk;
		if (Combo.IsBusy())
		{
			// During a swing the character walks slowly and keeps facing where it struck.
			MoveIntent.SpeedFactor = Params.AttackMoveFactor;
			MoveIntent.bCanTurn = false;
		}
		const double YawBefore = Movement.Yaw;
		StepMovement(Movement, MoveIntent, CameraYaw, Dt, Params.Movement);
		if (Intent.bFaceTarget && !Combo.IsBusy())
		{
			// Walking sideways around a held target: the body keeps looking at it, turning at the usual rate.
			const double MaxTurn = Params.Movement.TurnRate * Dt;
			Movement.Yaw = WrapAngle(YawBefore + FMath::Clamp(WrapAngle(Intent.TargetYaw - YawBefore), -MaxTurn, MaxTurn));
		}

		Velocity = Movement.Velocity;
		const double Lunge = Combo.GetLungeSpeed(Params.Combo);
		if (Lunge > 0.0)
		{
			Velocity += FVector2D(FMath::Cos(Movement.Yaw), FMath::Sin(Movement.Yaw)) * Lunge;
		}
	}

	double FPlayerMotion::GetInterpolatedYaw(double Alpha) const
	{
		const double T = FMath::Clamp(Alpha, 0.0, 1.0);
		return WrapAngle(PreviousYaw + WrapAngle(Movement.Yaw - PreviousYaw) * T);
	}

	ELocomotion FPlayerMotion::GetLocomotion(const FPlayerParams& Params) const
	{
		if (Dodge.IsDodging())
		{
			return ELocomotion::Dodge;
		}
		if (Combo.IsAttacking())
		{
			return static_cast<ELocomotion>(
				static_cast<int32>(ELocomotion::Attack1) + FMath::Clamp(Combo.GetStepIndex(), 0, ComboStepCount - 1));
		}
		const double Speed = Movement.Velocity.Size();
		if (Speed < Params.Movement.WalkSpeed * IdleSpeedFraction)
		{
			return ELocomotion::Idle;
		}
		// Between walking and running pace the animation follows whichever is closer.
		const double Middle = 0.5 * (Params.Movement.WalkSpeed + Params.Movement.RunSpeed);
		return Speed <= Middle ? ELocomotion::Walk : ELocomotion::Run;
	}
} // namespace Ceniza
