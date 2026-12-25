#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** Numbers of the third-person camera. They come from Data/Balance.csv (group Camera). Distances in cm, angles in radians. */
	struct FCameraParams
	{
		/** Wanted distance from the target point to the camera. */
		double Distance = 0.0;
		/** Closest the camera gets because of a character, and the distance below which the target point starts to rise. */
		double MinDistance = 0.0;
		/** Closest the camera may get when a wall, a rock or anything else solid is in the way. */
		double WallMinDistance = 0.0;
		/** At this distance (and closer) the target point is raised by all of RaiseHeight. */
		double RaiseFullDistance = 0.0;
		/** How high the target point rises to look over the head when the camera is very close. */
		double RaiseHeight = 0.0;
		/** Lowest and highest pitch. Positive pitch = the camera is above the target looking down. */
		double MinPitch = 0.0;
		double MaxPitch = 0.0;
		double InitialPitch = 0.0;
		/** Gap kept between the camera and the obstacle. */
		double CollisionMargin = 0.0;
		/** How fast the camera moves back out once the way is clear (per second, exponential). */
		double ZoomOutRate = 0.0;
		/** The body as the camera sees it: an upright cylinder around the character, from the feet up to HideTop. */
		double HideRadius = 0.0;
		double HideTop = 0.0;
		/** And around each body point of the current pose (head, hips, hands), under HideTop: the clips reach out of the cylinder. */
		double HidePointRadius = 0.0;
		/** How far outside the cylinder the camera must be before the character shows again. */
		double HideHysteresis = 0.0;
		/** Shortest time the character stays hidden. */
		double ShowDelay = 0.0;
		/** Shortest time between two reappearances; never under MinShowInterval. */
		double ShowInterval = 0.0;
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
		/** How far above its usual height the target point is now (only when the camera is very close). */
		double Raise = 0.0;
		/** How much the target point may rise before reaching a ceiling, an eave or a branch. */
		double Headroom = 0.0;
	};

	/** What the probe behind the camera finds: distance along its ray to each kind of obstacle (NoObstacle if none). */
	struct FCameraObstacles
	{
		/** Walls, rocks, trunks, roofs: the camera may come down to WallMinDistance so as not to go through them. */
		double Solid = TNumericLimits<double>::Max();
		/** Other characters: they never bring the camera closer than MinDistance. */
		double Soft = TNumericLimits<double>::Max();
	};

	/** Whether the character is hidden from its own camera, with the times that keep it from blinking. */
	struct FCameraBodyHide
	{
		bool bHidden = false;
		/** Seconds hidden so far. */
		double HiddenTime = 0.0;
		/** Seconds since it last showed again (large when it never did). */
		double SinceShow = 1.0e6;
	};

	/** Distance value meaning "nothing in the way". */
	inline constexpr double NoObstacle = TNumericLimits<double>::Max();

	/**
	 * Floor of FCameraParams::ShowInterval, in seconds. With at most one reappearance per interval longer than a second,
	 * there are never more than 3 changes of visibility in any second, whatever the camera does.
	 */
	inline constexpr double MinShowInterval = 1.01;

	CENIZALOGIC_API FCameraRig MakeCameraRig(double Yaw, const FCameraParams& Params);

	/**
	 * Turns the camera by the amounts the player asked for, in radians before sensitivity: RightRadians turns it to
	 * the right, UpRadians looks up (the camera goes down). Applies sensitivity and axis inversion, wraps yaw and
	 * clamps pitch to the limits. Non-finite amounts are ignored.
	 */
	CENIZALOGIC_API void ApplyLook(
		FCameraRig& Rig, double RightRadians, double UpRadians, const FLookSettings& Look, const FCameraParams& Params);

	/**
	 * Distance the camera may have given what is behind it. Never past a solid obstacle: it keeps CollisionMargin from
	 * it while it can, and below WallMinDistance it stops at the obstacle itself.
	 */
	CENIZALOGIC_API double AllowedCameraDistance(const FCameraObstacles& Obstacles, const FCameraParams& Params);

	/**
	 * Updates the distance: when the camera must come closer it cuts in at once (never see through a wall); when the way
	 * clears it moves back out smoothly.
	 */
	CENIZALOGIC_API void UpdateCameraDistance(FCameraRig& Rig, double Allowed, double Dt, const FCameraParams& Params);

	/** How high the target point wants to rise at this distance: 0 from MinDistance out, all of RaiseHeight up close. */
	CENIZALOGIC_API double CameraRaiseAt(double Distance, const FCameraParams& Params);

	/**
	 * One update of distance and target height. SweepBack(Raise) probes from the target point raised by Raise toward the
	 * camera; SweepUp(Height) returns how far the target point can travel upward, probing up to Height (NoObstacle if
	 * free). The world is only asked through these two. Yaw and pitch are never touched. Dt 0 only cuts in.
	 */
	CENIZALOGIC_API void UpdateCamera(FCameraRig& Rig, TFunctionRef<FCameraObstacles(double)> SweepBack,
		TFunctionRef<double(double)> SweepUp, double Dt, const FCameraParams& Params);

	/** Where the camera is from the character's feet, given the height of the target point without raise. */
	CENIZALOGIC_API FVector CameraOffsetFromFeet(const FCameraRig& Rig, double TargetHeight);

	/**
	 * Hides the character when the camera is inside its body or hair (BodyScale: the character's height scale; BodyPoints:
	 * where the parts of its current pose are, from the feet) and shows it again once the camera is clearly outside. Hiding is immediate;
	 * showing waits for ShowDelay and ShowInterval. Returns whether it is hidden.
	 */
	CENIZALOGIC_API bool UpdateCameraBodyHide(FCameraBodyHide& State, const FVector& CameraFromFeet, TConstArrayView<FVector> BodyPoints,
		double BodyScale, double Dt, const FCameraParams& Params);

	/**
	 * Share of its size a mark in the world keeps at this depth along the view, so that on screen it never grows past how
	 * it looks at ReferenceDepth: 1 from there out, in proportion to the depth closer in. A broken reading changes nothing.
	 */
	CENIZALOGIC_API double MarkerDepthScale(double Depth, double ReferenceDepth);

	/** Unit vector from the target toward the camera, in engine axes (X forward, Y right, Z up). */
	CENIZALOGIC_API FVector CameraBackDirection(const FCameraRig& Rig);
} // namespace Ceniza
