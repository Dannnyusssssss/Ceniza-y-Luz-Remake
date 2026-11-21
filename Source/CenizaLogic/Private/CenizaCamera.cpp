#include "CenizaCamera.h"

#include "CenizaMovement.h"

namespace Ceniza
{
	FCameraRig MakeCameraRig(double Yaw, const FCameraParams& Params)
	{
		FCameraRig Rig;
		Rig.Yaw = WrapAngle(Yaw);
		Rig.Pitch = FMath::Clamp(Params.InitialPitch, Params.MinPitch, Params.MaxPitch);
		Rig.Distance = Params.Distance;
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

	double AllowedCameraDistance(double ObstacleDistance, const FCameraParams& Params)
	{
		return FMath::Clamp(ObstacleDistance - Params.CollisionMargin, Params.MinDistance, Params.Distance);
	}

	void UpdateCameraDistance(FCameraRig& Rig, double ObstacleDistance, double Dt, const FCameraParams& Params)
	{
		const double Allowed = AllowedCameraDistance(ObstacleDistance, Params);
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

	FVector CameraBackDirection(const FCameraRig& Rig)
	{
		const double CosPitch = FMath::Cos(Rig.Pitch);
		return FVector(-FMath::Cos(Rig.Yaw) * CosPitch, -FMath::Sin(Rig.Yaw) * CosPitch, FMath::Sin(Rig.Pitch));
	}
} // namespace Ceniza
