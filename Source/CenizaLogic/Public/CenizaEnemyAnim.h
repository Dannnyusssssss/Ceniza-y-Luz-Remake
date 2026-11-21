#pragma once

#include "CoreMinimal.h"

#include "CenizaEnemy.h"

namespace Ceniza
{
	/** The six clips each enemy has (A_<Enemy>_Idle, _Move, _Windup, _Attack, _Stagger, _Spawn). The values index arrays. */
	enum class EEnemyClip : uint8
	{
		Idle,
		Move,
		Windup,
		/** Lasts Active + Recover: it starts with the harmful part (the impact is at its start) and goes on through the recovery. */
		Attack,
		Stagger,
		Spawn,
	};

	inline constexpr int32 EnemyClipCount = 6;

	/** Numbers of the enemy animation. */
	struct FEnemyAnimParams
	{
		/** Fade, in seconds, when the clip changes (Anim.BlendAction). 0 = cut. */
		double Fade = 0.0;
		/** The enemy counts as walking above this speed (cm/s). */
		double MoveThreshold = 10.0;
		/** Length of each clip, in seconds (the game layer reads it from the clips); 0 or less = a single pose. */
		double ClipLength[EnemyClipCount] = {};
	};

	/** One clip to play now. */
	struct FEnemyAnimLayer
	{
		EEnemyClip Clip = EEnemyClip::Idle;
		/** Seconds into the clip (inside [0, length) for the looping ones, held at the end for the others). */
		double Time = 0.0;
		bool bLooping = false;
		/** Share of the pose; the weights of the layers add up to 1. */
		double Weight = 1.0;
	};

	/** What to draw: the current clip and, while it fades in, the one it replaces. */
	struct FEnemyAnimPose
	{
		FEnemyAnimLayer Layers[2];
		int32 Count = 0;
	};

	/** True for the clips that repeat (Idle and Move). */
	CENIZALOGIC_API bool IsEnemyClipLooping(EEnemyClip Clip);

	/**
	 * The clip that goes with a phase. Walking (Chase, Circle) plays Move when the enemy is really moving and Idle when not;
	 * Recover goes on with the Attack clip; a fading or gone enemy keeps the clip it had (Previous).
	 */
	CENIZALOGIC_API EEnemyClip SelectEnemyClip(EEnemyPhase Phase, bool bMoving, EEnemyClip Previous);

	/**
	 * Plays the clips an enemy phase asks for, with a short fade between them. Pure: the game layer gives it the phase and the speed
	 * every logic step and draws the pose. Windup, Attack, Stagger and Spawn start from their beginning each time the phase starts,
	 * so the clips line up with the logic.
	 */
	class CENIZALOGIC_API FEnemyAnimator
	{
	public:
		/** Starts playing Start from its beginning, with no fade. */
		void Reset(const FEnemyAnimParams& InParams, EEnemyClip Start);

		/** Advances Dt seconds. MoveSpeed is the speed the enemy decided to walk at (FEnemy::GetMoveVelocity). */
		void Step(double Dt, EEnemyPhase Phase, double MoveSpeed);

		const FEnemyAnimPose& GetPose() const { return Pose; }

		EEnemyClip GetClip() const { return Pose.Layers[0].Clip; }

	private:
		double Advance(const FEnemyAnimLayer& Layer, double Dt) const;

		FEnemyAnimParams Params;
		FEnemyAnimPose Pose;
	};
} // namespace Ceniza
