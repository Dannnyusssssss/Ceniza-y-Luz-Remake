#pragma once

#include "CoreMinimal.h"

#include "CenizaCombo.h"
#include "CenizaDodge.h"
#include "CenizaLogicEvent.h"
#include "CenizaMovement.h"

namespace Ceniza
{
	/** Everything the player's motion needs from the data (Data/Balance.csv, groups Player, Dodge, Combo and Combo1..3). */
	struct FPlayerParams
	{
		FMovementParams Movement;
		FDodgeParams Dodge;
		FComboParams Combo;
		/** Fraction of the walking top speed kept while a swing is on (Player.AttackMoveFactor). */
		double AttackMoveFactor = 1.0;
		/** A dodge press this recent is kept until the roll can start (Dodge.InputBuffer), in seconds. */
		double DodgeInputBuffer = 0.0;
	};

	/** What the player asks for in one step. */
	struct FPlayerIntent
	{
		/** Local axes: X = right, Y = forward; the length is the tilt (0 to 1). */
		FVector2D Move = FVector2D::ZeroVector;
		bool bWalk = false;
		/** The dodge button was pressed since the last step. */
		bool bDodge = false;
		/** The attack button was pressed since the last step. */
		bool bAttack = false;
		/** The attack button is down: the combo repeats. */
		bool bAttackHeld = false;
		/**
		 * The target lock holds an enemy: the character faces TargetYaw (radians) instead of where it walks, and a new swing turns
		 * toward it. The roll still goes where the player pushes. The camera is not involved: it never turns by itself.
		 */
		bool bFaceTarget = false;
		double TargetYaw = 0.0;
	};

	/** What the character is doing, to pick the animation. */
	enum class ELocomotion : uint8
	{
		Idle,
		Walk,
		Run,
		Dodge,
		/** The three swings of the combo, in order. */
		Attack1,
		Attack2,
		Attack3,
	};

	/** Below this fraction of the walking speed the character counts as standing still. */
	inline constexpr double IdleSpeedFraction = 0.1;

	/**
	 * Motion of the player character: movement relative to the camera, the dodge roll and the 3-hit combo (the roll can
	 * cut a swing short once its blade is done; a swing slows the walk and lunges forward). Advances only in fixed
	 * steps of FixedStepSeconds (Step is called once per logic step) and owns no engine state: the game layer reads
	 * the velocity and facing and applies them to the actor.
	 */
	class CENIZALOGIC_API FPlayerMotion
	{
	public:
		/** Starts standing still, facing InYaw. */
		void Reset(double InYaw);

		/** One fixed step. StepIndex is the global logic step count (goes into the events). */
		void Step(const FPlayerIntent& Intent, double CameraYaw, const FPlayerParams& Params, int64 StepIndex, TArray<FLogicEvent>& Events);

		/**
		 * An ability takes over (the Pulse leaves the hand, the Dash starts): the swing and the kept dodge press are dropped,
		 * the walk stops and the character faces InYaw.
		 */
		void Interrupt(double InYaw);

		/** Velocity on the ground plane for this step, in cm/s (the lunge of a swing included). */
		const FVector2D& GetVelocity() const { return Velocity; }

		double GetYaw() const { return Movement.Yaw; }

		/** Facing before the last step, to interpolate the render with the stepper's alpha. */
		double GetPreviousYaw() const { return PreviousYaw; }

		/** Facing between the previous and the current step, by the shortest way. */
		double GetInterpolatedYaw(double Alpha) const;

		const FDodge& GetDodge() const { return Dodge; }

		FDodge& GetMutableDodge() { return Dodge; }

		const FCombo& GetCombo() const { return Combo; }

		bool IsInvulnerable(const FPlayerParams& Params) const { return Dodge.IsInvulnerable(Params.Dodge); }

		ELocomotion GetLocomotion(const FPlayerParams& Params) const;

	private:
		/** Starts the buffered roll if the dodge is ready and the combo lets go. True if a roll started. */
		bool TryBufferedDodge(const FVector2D& Wanted, const FPlayerParams& Params, int64 StepIndex, TArray<FLogicEvent>& Events);

		FMovementState Movement;
		FDodge Dodge;
		FCombo Combo;
		/** What the actor moves with: the walk velocity plus the lunge. */
		FVector2D Velocity = FVector2D::ZeroVector;
		double PreviousYaw = 0.0;
		double DodgeBufferAge = 0.0;
		bool bDodgeBuffered = false;
	};
} // namespace Ceniza
