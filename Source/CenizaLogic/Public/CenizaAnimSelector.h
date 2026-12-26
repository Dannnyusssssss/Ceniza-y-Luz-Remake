#pragma once

#include "CoreMinimal.h"

#include "CenizaCombo.h"
#include "CenizaFixedStep.h"
#include "CenizaPlayerMotion.h"

namespace Ceniza
{
	/**
	 * The eleven clips Alba and Ciro share (A_Idle, A_Walk, A_Run, A_Dodge, A_Attack1..3, A_Hurt, A_Fall, A_Air, A_Pulse).
	 * The values index arrays.
	 */
	enum class EAnimClip : uint8
	{
		Idle,
		Walk,
		Run,
		Dodge,
		Attack1,
		Attack2,
		Attack3,
		Hurt,
		Fall,
		/** In the air and during the Dash. EAnimClip::Fall is the collapse of a defeat, never this. */
		Air,
		/** The shot of the Pulse: only the trunk and arms, over whatever the legs do. */
		Pulse,
	};

	inline constexpr int32 AnimClipCount = 11;

	/** The most clips the selector ever asks to play at once. */
	inline constexpr int32 MaxAnimLayers = 2;

	/** Numbers of the animation: fades from Data/Balance.csv (group Anim), speeds from the movement, lengths of the clips. */
	struct FAnimParams
	{
		/** Fade, in seconds, into locomotion (Idle, Walk, Run) or into the air state (Anim.BlendLocomotion). */
		double BlendLocomotion = 0.0;
		/** Fade, in seconds, into an action: dodge, swing or hurt (Anim.BlendAction). */
		double BlendAction = 0.0;
		/** Speeds, in cm/s, at which Walk and Run play alone (Player.WalkSpeed, Player.RunSpeed). */
		double WalkSpeed = 0.0;
		double RunSpeed = 0.0;
		/**
		 * Length of each clip, in seconds (the game layer reads it from the clips). It wraps the looping clips (Idle, Walk, Run)
		 * Fall) and syncs Walk with Run. A length of 0 or less counts as a clip with a single pose (time 0).
		 */
		double ClipLength[AnimClipCount] = {};
		/** A_Air past AirLoopTo goes on from AirLoopFrom: entry, loop (Anim.AirLoopFrom, Anim.AirLoopTo). */
		double AirLoopFrom = 0.0;
		double AirLoopTo = 0.0;
		/** The gesture of the Pulse comes in and goes out over these (Anim.PulseFadeIn, Anim.PulseFadeOut). */
		double PulseFadeIn = 0.0;
		double PulseFadeOut = 0.0;
	};

	/** What the selector needs to know about the player this step. Build it with MakeAnimInput. */
	struct FAnimInput
	{
		/** Speed on the ground plane, in cm/s. */
		double Speed = 0.0;
		/** False while the character is in the air. */
		bool bGrounded = true;
		/** Carried by the Dash. */
		bool bDashing = false;
		/** Seconds since the last Pulse was fired; negative with none. */
		double PulseTime = -1.0;
		bool bDodging = false;
		/** Seconds into the roll (FDodge::GetTime). */
		double DodgeTime = 0.0;
		bool bAttacking = false;
		/** The swing, 0 to ComboStepCount - 1. */
		int32 AttackStep = 0;
		/** Seconds into the swing (FCombo::GetTime). A swing that chains starts with the leftover of the previous one. */
		double AttackTime = 0.0;
		/** True while the reaction to a hit lasts. */
		bool bHurt = false;
		/** Seconds since the hit. */
		double HurtTime = 0.0;
		/** The player has no health left: the collapse (A_Fall) plays and holds its last pose. Wins over everything. */
		bool bDefeated = false;
		/** Seconds since the defeat. */
		double DefeatTime = 0.0;
	};

	/** One clip to play now. */
	struct FAnimLayer
	{
		EAnimClip Clip = EAnimClip::Idle;
		/** Seconds into the clip. Looping clips stay inside [0, length). Add Alpha * FixedStepSeconds to draw between steps. */
		double Time = 0.0;
		/** Share of the pose, in [0, 1]. The weights of all the layers add up to 1. */
		double Weight = 0.0;
		/** True if the clip repeats; false if it plays once and holds its last pose. */
		bool bLooping = false;
	};

	/** The clips to blend now: Count is 1 or 2, and the weights add up to 1. */
	struct FAnimPose
	{
		int32 Count = 0;
		FAnimLayer Layers[MaxAnimLayers];
		/** A gesture over the trunk and arms only (Upper.Weight of it), on top of the layers above. */
		bool bUpper = false;
		FAnimLayer Upper;
	};

	/**
	 * Fills the input from the logic of the player. Speed comes from the velocity, the roll and the swing from their state
	 * machines; whether it is in the air and whether it was hurt come from the game layer.
	 */
	CENIZALOGIC_API FAnimInput MakeAnimInput(const FPlayerMotion& Motion, bool bGrounded, bool bHurt, double HurtTime);

	/**
	 * Chooses the clips to play and how to blend them, from the logic state of the player; the game layer only plays what it
	 * says. Advances in fixed steps (Step once per logic step) and owns no engine state.
	 *
	 *  - Locomotion blends Idle, Walk and Run by speed: Idle with Walk up to WalkSpeed, Walk with Run up to RunSpeed. Walk and Run
	 *    share one phase, so their feet stay in step however the speed changes.
	 *  - Priority of the states: hurt, Dash (the air clip), roll, swing, air, locomotion. Actions play from the time the logic reports (the
	 * combo's or the roll's own clock), so the blow of a clip lands on HitFrom..HitTo of the data.
	 *  - Changing state fades the old pose out and the new one in over BlendAction (into an action) or BlendLocomotion (into
	 *    the rest), linearly: the new weight reaches 1 exactly after that long. The pose before the change keeps playing while
	 *    it fades, so there is no jump when swings chain or a swing is cut short by a roll.
	 *  - The shot of the Pulse is one more layer over the trunk, from its first frame; a swing begun after it takes the arms
	 *    back, and a Dash drops it for good (the hand would end up by the knee).
	 *  - At most two clips at once (besides that gesture). A locomotion mix that has to share the pose with a fade is reduced to its main
	 * clip, and the second clip comes back over BlendLocomotion once the fade is done. Two small pops are the price of the limit, both
	 *    between near-standing poses: leaving a Walk/Run mix in the very step an action starts, and a change of the main clip
	 *    (say Walk to Idle, stopping right after a roll) while the fade into locomotion is on; the latter moves at most twice
	 *    the weight the incoming clip has at that moment.
	 */
	class CENIZALOGIC_API FAnimSelector
	{
	public:
		void Reset();

		/** One fixed step of Dt seconds. Returns the pose for this step. */
		const FAnimPose& Step(const FAnimInput& Input, const FAnimParams& Params, double Dt = FixedStepSeconds);

		const FAnimPose& GetPose() const { return Pose; }

		/** True while one state fades into another. */
		bool IsFading() const { return bFading; }

		/** Progress of the fade in [0, 1] (1 when none is on). */
		double GetFadeWeight() const { return FadeWeight; }

	private:
		/** The states the player can be in, to the animation. */
		enum class EState : uint8
		{
			Locomotion,
			Dodge,
			Attack1,
			Attack2,
			Attack3,
			Hurt,
			Air,
			Defeated,
		};

		struct FOutgoing
		{
			EAnimClip Clip = EAnimClip::Idle;
			double Time = 0.0;
			bool bLooping = false;
		};

		static EState ChooseState(const FAnimInput& Input);
		static EAnimClip ClipOfState(EState Which);
		static double ActionTime(EState Which, const FAnimInput& Input);

		void BeginTransition(EState Next, const FAnimInput& Input, const FAnimParams& Params);
		void BuildUpper(const FAnimInput& Input, const FAnimParams& Params, double Dt);
		static double AirClipTime(double Time, const FAnimParams& Params);
		void AdvanceClocks(const FAnimInput& Input, const FAnimParams& Params, double Dt);
		void BuildPose(const FAnimInput& Input, const FAnimParams& Params);
		/** Locomotion clips with their weights (1 or 2). */
		int32 LocomotionMix(double Speed, const FAnimParams& Params, FAnimLayer* Out) const;
		double ClipTime(EAnimClip Clip, double Time, const FAnimParams& Params) const;

		FAnimPose Pose;
		EState State = EState::Locomotion;
		FOutgoing Outgoing;
		bool bFading = false;
		double FadeElapsed = 0.0;
		double FadeDuration = 0.0;
		double FadeWeight = 1.0;
		/** How much of the second locomotion clip is in the pose after a fade, in [0, 1]. */
		double MixRamp = 1.0;
		/** Phase (0 to 1) of the Walk and Run cycles, shared. */
		double GaitPhase = 0.0;
		double IdleTime = 0.0;
		double AirTime = 0.0;
		/** Time of the action in the last step, to notice a restart of the same action. */
		double LastActionTime = 0.0;
		/** The clock of the last shot's gesture, to tell a new shot from the same one. */
		double LastPulseTime = 0.0;
		/** A Dash took the gesture of the shot under way: it does not come back half done. */
		bool bPulseCut = false;
		bool bStarted = false;
	};
} // namespace Ceniza
