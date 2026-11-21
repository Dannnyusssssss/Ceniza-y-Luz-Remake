#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** Numbers of the third-person camera. They come from Data/Balance.csv (group Camera). Distances in cm, angles in radians. */
	struct FCameraParams
	{
		/** Wanted distance from the target point to the camera. */
		double Distance = 0.0;
		/** Closest the camera may get when something is in the way. */
		double MinDistance = 0.0;
		/** Lowest and highest pitch. Positive pitch = the camera is above the target looking down. */
		double MinPitch = 0.0;
		double MaxPitch = 0.0;
		double InitialPitch = 0.0;
		/** Gap kept between the camera and the obstacle. */
		double CollisionMargin = 0.0;
		/** How fast the camera moves back out once the way is clear (per second, exponential). */
		double ZoomOutRate = 0.0;
	};

	/** The player's look settings (from the settings). */
	struct FLookSettings
	{
		double Sensitivity = 1.0;
		bool bInvertX = false;
		bool bInvertY = false;
	};

	/**
	 * Orbit of the camera around the target. It only turns when the player asks (ApplyLook): updating the distance
	 * never changes yaw or pitch, and there is no automatic recentering, not even when the character moves.
	 */
	struct FCameraRig
	{
		/** Where the camera looks on the ground plane (0 = +X), growing toward +Y. */
		double Yaw = 0.0;
		/** Positive = the camera is above the target looking down. */
		double Pitch = 0.0;
		/** Current distance (shorter than wanted when something is behind the character). */
		double Distance = 0.0;
	};

	/** Distance value meaning "nothing in the way". */
	inline constexpr double NoObstacle = TNumericLimits<double>::Max();

	CENIZALOGIC_API FCameraRig MakeCameraRig(double Yaw, const FCameraParams& Params);

	/**
	 * Turns the camera by the amounts the player asked for, in radians before sensitivity: RightRadians turns it to
	 * the right, UpRadians looks up (the camera goes down). Applies sensitivity and axis inversion, wraps yaw and
	 * clamps pitch to the limits. Non-finite amounts are ignored.
	 */
	CENIZALOGIC_API void ApplyLook(
		FCameraRig& Rig, double RightRadians, double UpRadians, const FLookSettings& Look, const FCameraParams& Params);

	/** Distance the camera may have given the distance to the first obstacle along its ray (NoObstacle if none). */
	CENIZALOGIC_API double AllowedCameraDistance(double ObstacleDistance, const FCameraParams& Params);

	/**
	 * Updates the distance with the fixed step: when something comes closer than the current distance the camera cuts
	 * in at once (never see through a wall); when the way clears it moves back out smoothly.
	 */
	CENIZALOGIC_API void UpdateCameraDistance(FCameraRig& Rig, double ObstacleDistance, double Dt, const FCameraParams& Params);

	/** Unit vector from the target toward the camera, in engine axes (X forward, Y right, Z up). */
	CENIZALOGIC_API FVector CameraBackDirection(const FCameraRig& Rig);
} // namespace Ceniza
