#include "CenizaCamera.h"

#include "CenizaMovement.h"

namespace Ceniza
{
	namespace
	{
		/** A raise of the target point too small to see, in cm. */
		constexpr double RaiseEpsilon = 0.05;
		/** A mark is never scaled to nothing (this close it is in front of the near plane anyway). */
		constexpr double MinMarkerShare = 0.01;
	} // namespace

	FCameraRig MakeCameraRig(double Yaw, const FCameraParams& Params)
	{
		FCameraRig Rig;
		Rig.Yaw = WrapAngle(Yaw);
		Rig.Pitch = FMath::Clamp(Params.InitialPitch, Params.MinPitch, Params.MaxPitch);
		Rig.Distance = Params.Distance;
		Rig.Headroom = Params.RaiseHeight;
		return Rig;
	}

	void ApplyLook(FCameraRig& Rig, double RightRadians, double UpRadians, const FLookSettings& Look, const FCameraParams& Params)
	{
		if (!FMath::IsFinite(RightRadians) || !FMath::IsFinite(UpRadians) || !FMath::IsFinite(Look.Sensitivity))
		{
			return;
		}
		const double Right = RightRadians * Look.Sensitivity * (Look.bInvertX ? -1.0 : 1.0);
		const double Up = UpRadians * Look.Sensitivity * (Look.bInvertY ? -1.0 : 1.0);
		Rig.Yaw = WrapAngle(Rig.Yaw + Right);
		// Looking up moves the camera down, so the pitch (camera above the target) decreases.
		Rig.Pitch = FMath::Clamp(Rig.Pitch - Up, Params.MinPitch, Params.MaxPitch);
	}

	double AllowedCameraDistance(const FCameraObstacles& Obstacles, const FCameraParams& Params)
	{
		double Allowed = Params.Distance;
		// Comparisons with NaN are false: a broken reading counts as nothing in the way.
		if (Obstacles.Solid < NoObstacle)
		{
			const double Kept = FMath::Max(Obstacles.Solid - Params.CollisionMargin, Params.WallMinDistance);
			Allowed = FMath::Min(Allowed, FMath::Max(FMath::Min(Kept, Obstacles.Solid), 0.0));
		}
		if (Obstacles.Soft < NoObstacle)
		{
			Allowed = FMath::Min(Allowed, FMath::Max(Obstacles.Soft - Params.CollisionMargin, Params.MinDistance));
		}
		return Allowed;
	}

	void UpdateCameraDistance(FCameraRig& Rig, double Allowed, double Dt, const FCameraParams& Params)
	{
		if (!FMath::IsFinite(Allowed))
		{
			return;
		}
		if (Allowed <= Rig.Distance)
		{
			// Closer is a cut, not a slide: a smoothed approach would show the inside of the wall.
			Rig.Distance = Allowed;
			return;
		}
		if (!(Dt > 0.0))
		{
			return;
		}
		const double Blend = 1.0 - FMath::Exp(-Params.ZoomOutRate * Dt);
		Rig.Distance = FMath::Min(Rig.Distance + (Allowed - Rig.Distance) * Blend, Allowed);
	}

	double CameraRaiseAt(double Distance, const FCameraParams& Params)
	{
		if (!(Distance < Params.MinDistance) || !(Params.RaiseHeight > 0.0))
		{
			return 0.0;
		}
		const double Span = Params.MinDistance - Params.RaiseFullDistance;
		const double Near = Span > 0.0 ? FMath::Clamp((Params.MinDistance - Distance) / Span, 0.0, 1.0) : 1.0;
		return Params.RaiseHeight * Near * Near * (3.0 - 2.0 * Near);
	}

	void UpdateCamera(FCameraRig& Rig, TFunctionRef<FCameraObstacles(double)> SweepBack, TFunctionRef<double(double)> SweepUp, double Dt,
		const FCameraParams& Params)
	{
		double Allowed = AllowedCameraDistance(SweepBack(0.0), Params);
		const double Blend = Dt > 0.0 ? 1.0 - FMath::Exp(-Params.ZoomOutRate * Dt) : 0.0;
		// The height follows the distance the camera is about to have: up at once with it, down as smoothly as it moves out.
		double Height = CameraRaiseAt(FMath::Min(Rig.Distance, Allowed), Params);
		if (Height < Rig.Raise)
		{
			Height = Rig.Raise + (Height - Rig.Raise) * Blend;
			// The tail of the exponential ends here: in the open the framing is exactly the usual one.
			Height = Height < RaiseEpsilon ? 0.0 : Height;
		}
		double Raise = 0.0;
		if (Height > 0.0)
		{
			const double Travel = SweepUp(Params.RaiseHeight + Params.CollisionMargin);
			double Free = Params.RaiseHeight;
			if (Travel < NoObstacle)
			{
				Free = FMath::Clamp(Travel - Params.CollisionMargin, 0.0, Params.RaiseHeight);
			}
			else if (FMath::IsNaN(Travel))
			{
				Free = 0.0;
			}
			// Down under an eave at once, back up smoothly once past it.
			Rig.Headroom = Free <= Rig.Headroom ? Free : Rig.Headroom + (Free - Rig.Headroom) * Blend;
			Raise = FMath::Min(Height, Rig.Headroom);
		}
		else
		{
			Rig.Headroom = Params.RaiseHeight;
		}
		if (Raise > 0.0)
		{
			// From higher up the way back is another one: the camera keeps clear of both.
			Allowed = FMath::Min(Allowed, AllowedCameraDistance(SweepBack(Raise), Params));
		}
		Rig.Raise = Raise;
		UpdateCameraDistance(Rig, Allowed, Dt, Params);
	}

	FVector CameraOffsetFromFeet(const FCameraRig& Rig, double TargetHeight)
	{
		return FVector(0.0, 0.0, TargetHeight + Rig.Raise) + CameraBackDirection(Rig) * Rig.Distance;
	}

	bool UpdateCameraBodyHide(FCameraBodyHide& State, const FVector& CameraFromFeet, TConstArrayView<FVector> BodyPoints, double BodyScale,
		double Dt, const FCameraParams& Params)
	{
		const double Step = Dt > 0.0 && FMath::IsFinite(Dt) ? Dt : 0.0;
		State.SinceShow = FMath::Min(State.SinceShow + Step, 1.0e6);
		State.HiddenTime = State.bHidden ? FMath::Min(State.HiddenTime + Step, 1.0e6) : 0.0;
		if (CameraFromFeet.ContainsNaN() || !FMath::IsFinite(BodyScale) || !(BodyScale > 0.0))
		{
			return State.bHidden;
		}
		const double Extra = State.bHidden ? Params.HideHysteresis : 0.0;
		const double Radius = Params.HideRadius * BodyScale + Extra;
		const double Top = Params.HideTop * BodyScale + Extra;
		bool bInside = FMath::Square(CameraFromFeet.X) + FMath::Square(CameraFromFeet.Y) < FMath::Square(Radius);
		const double PointRadius = Params.HidePointRadius * BodyScale + Extra;
		for (const FVector& Point : BodyPoints)
		{
			// A broken point is never near: the comparison with NaN is false.
			bInside = bInside || FVector::DistSquared(CameraFromFeet, Point) < FMath::Square(PointRadius);
		}
		// Above the hair the camera looks over the head: nothing of the body is around it.
		bInside = bInside && CameraFromFeet.Z < Top && CameraFromFeet.Z > -Radius;
		if (!State.bHidden && bInside)
		{
			State.bHidden = true;
			State.HiddenTime = 0.0;
		}
		else if (State.bHidden && !bInside && State.HiddenTime >= Params.ShowDelay &&
				 State.SinceShow >= FMath::Max(Params.ShowInterval, MinShowInterval))
		{
			State.bHidden = false;
			State.SinceShow = 0.0;
		}
		return State.bHidden;
	}

	double MarkerDepthScale(double Depth, double ReferenceDepth)
	{
		if (FMath::IsNaN(Depth) || !FMath::IsFinite(ReferenceDepth) || !(ReferenceDepth > 0.0))
		{
			return 1.0;
		}
		return FMath::Clamp(Depth / ReferenceDepth, MinMarkerShare, 1.0);
	}

	FVector CameraBackDirection(const FCameraRig& Rig)
	{
		const double CosPitch = FMath::Cos(Rig.Pitch);
		return FVector(-FMath::Cos(Rig.Yaw) * CosPitch, -FMath::Sin(Rig.Yaw) * CosPitch, FMath::Sin(Rig.Pitch));
	}
} // namespace Ceniza
