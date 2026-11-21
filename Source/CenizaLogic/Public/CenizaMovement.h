#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/*
	 * Ground plane conventions, the same as the engine's: X forward, Y right, angles in radians, yaw 0 looks along +X
	 * and grows turning toward +Y. Distances in centimetres, speeds in cm/s, accelerations in cm/s2.
	 */

	/** Numbers of walking and running. They come from Data/Balance.csv (group Player). */
	struct FMovementParams
	{
		double WalkSpeed = 0.0;
		double RunSpeed = 0.0;
		double Acceleration = 0.0;
		double Deceleration = 0.0;
		/** Radians per second the character turns toward the direction it moves. */
		double TurnRate = 0.0;
	};

	/** What the player wants this step, already translated from keys or stick. */
	struct FMovementIntent
	{
		/** Local axes: X = right, Y = forward. The length is the tilt (0 to 1; longer vectors count as 1). */
		FVector2D Move = FVector2D::ZeroVector;
		bool bWalk = false;
		/** Multiplies the top speed (another system, such as combat, can slow the character down). */
		double SpeedFactor = 1.0;
		/** False keeps the character facing where it is (for example during a combo step). */
		bool bCanTurn = true;
	};

	struct FMovementState
	{
		FVector2D Velocity = FVector2D::ZeroVector;
		double Yaw = 0.0;
	};

	/** Brings an angle into (-PI, PI]. Non-finite input gives 0. */
	CENIZALOGIC_API double WrapAngle(double Radians);

	/** Moves Current toward Target by at most MaxDelta, along the straight line between them. */
	CENIZALOGIC_API FVector2D ApproachVector(const FVector2D& Current, const FVector2D& Target, double MaxDelta);

	/**
	 * Turns the local input (X right, Y forward) into a direction in the world according to where the camera looks.
	 * The result is as long as the input tilt, never longer than 1; tiny or non-finite input gives zero.
	 */
	CENIZALOGIC_API FVector2D CameraRelativeDirection(const FVector2D& LocalInput, double CameraYaw);

	/** Advances one step of Dt seconds: accelerates or brakes toward the target velocity and turns toward the movement. */
	CENIZALOGIC_API void StepMovement(
		FMovementState& State, const FMovementIntent& Intent, double CameraYaw, double Dt, const FMovementParams& Params);
} // namespace Ceniza
