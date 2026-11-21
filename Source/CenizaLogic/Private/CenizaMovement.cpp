#include "CenizaMovement.h"

namespace Ceniza
{
	namespace
	{
		/** Input shorter than this counts as no input (stick noise, rounding). */
		constexpr double MinInputLength = 1e-4;

		bool IsFinite(const FVector2D& V)
		{
			return FMath::IsFinite(V.X) && FMath::IsFinite(V.Y);
		}
	} // namespace

	double WrapAngle(double Radians)
	{
		if (!FMath::IsFinite(Radians))
		{
			return 0.0;
		}
		double Angle = FMath::Fmod(Radians, UE_DOUBLE_TWO_PI);
		if (Angle <= -UE_DOUBLE_PI)
		{
			Angle += UE_DOUBLE_TWO_PI;
		}
		else if (Angle > UE_DOUBLE_PI)
		{
			Angle -= UE_DOUBLE_TWO_PI;
		}
		return Angle;
	}

	FVector2D ApproachVector(const FVector2D& Current, const FVector2D& Target, double MaxDelta)
	{
		const FVector2D Delta = Target - Current;
		const double Length = Delta.Size();
		if (Length <= MaxDelta || Length < UE_DOUBLE_SMALL_NUMBER)
		{
			return Target;
		}
		return Current + Delta * (MaxDelta / Length);
	}

	FVector2D CameraRelativeDirection(const FVector2D& LocalInput, double CameraYaw)
	{
		if (!IsFinite(LocalInput) || !FMath::IsFinite(CameraYaw))
		{
			return FVector2D::ZeroVector;
		}
		const double Length = LocalInput.Size();
		if (Length < MinInputLength)
		{
			return FVector2D::ZeroVector;
		}
		const FVector2D Unit = LocalInput / Length;
		const double Tilt = FMath::Min(Length, 1.0);
		const double Sin = FMath::Sin(CameraYaw);
		const double Cos = FMath::Cos(CameraYaw);
		// Camera forward is (Cos, Sin); camera right is (-Sin, Cos).
		return FVector2D(Unit.Y * Cos - Unit.X * Sin, Unit.Y * Sin + Unit.X * Cos) * Tilt;
	}

	void StepMovement(FMovementState& State, const FMovementIntent& Intent, double CameraYaw, double Dt, const FMovementParams& Params)
	{
		if (!(Dt > 0.0))
		{
			return;
		}
		const FVector2D Direction = CameraRelativeDirection(Intent.Move, CameraYaw);
		const bool bHasInput = !Direction.IsNearlyZero(MinInputLength);

		const double TopSpeed = (Intent.bWalk ? Params.WalkSpeed : Params.RunSpeed) * FMath::Max(Intent.SpeedFactor, 0.0);
		const FVector2D Target = Direction * TopSpeed;
		const double Rate = (bHasInput ? Params.Acceleration : Params.Deceleration) * Dt;
		State.Velocity = ApproachVector(State.Velocity, Target, Rate);

		if (bHasInput && Intent.bCanTurn)
		{
			const double TargetYaw = FMath::Atan2(Direction.Y, Direction.X);
			const double MaxTurn = Params.TurnRate * Dt;
			const double Diff = WrapAngle(TargetYaw - State.Yaw);
			State.Yaw = WrapAngle(State.Yaw + FMath::Clamp(Diff, -MaxTurn, MaxTurn));
		}
	}
} // namespace Ceniza
