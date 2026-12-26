#pragma once

#include "CoreMinimal.h"

#include "CenizaGuardian.h"

/*
 * What is seen of the Guardian, decided from its rules alone: which clip plays and where in it, how bright its core is,
 * how far it has faded, whether it wears its armour, how far the spikes are out and what the warnings on the ground show.
 * The game layer only draws it.
 */
namespace Ceniza
{
	/** The clips of the Guardian (A_Guardian_<name>). The values index arrays. */
	enum class EGuardianClip : uint8
	{
		Idle,
		Move,
		Awaken,
		Sweep,
		Spikes,
		Shards,
		Shield,
		Stagger,
		Hurt,
		Defeat,
	};

	inline constexpr int32 GuardianClipCount = 10;

	/** The marks of an attack clip, in seconds into it: the blow shows at Impact and is over at ActiveEnd. */
	struct FGuardianClipMarks
	{
		double Impact = 0.0;
		double ActiveEnd = 0.0;
	};

	/** Numbers of what is seen (Data/Balance.csv, group GuardianView). Seconds and centimetres. */
	struct FGuardianViewParams
	{
		FGuardianClipMarks Sweep;
		FGuardianClipMarks Spikes;
		FGuardianClipMarks Shards;
		/** Fade between two clips. */
		double ClipFade = 0.0;
		/** Seconds into the stagger at which the broken armour is gone. */
		double ArmorHideAt = 0.0;
		/** The core while asleep, with the armour on and as it dies (1 is its usual light). */
		double GlowAsleep = 1.0;
		double GlowArmored = 1.0;
		double GlowDying = 1.0;
		/** Seconds into the death: the core dims between these two and the body starts to fade at FadeFrom. */
		double DimFrom = 0.0;
		double DimTo = 0.0;
		double FadeFrom = 0.0;
		/** How long a warning on the ground takes to appear and to go. */
		double MarkFadeIn = 0.0;
		double MarkFadeOut = 0.0;
		/** Length of the fan of the shards drawn on the ground. */
		double ShardMarkRadius = 0.0;
		/** How deep a spike waits under the ground and how long it takes to come out and to sink back. */
		double SpikeBuried = 0.0;
		double SpikeRise = 0.0;
		double SpikeSink = 0.0;
		/** A shard leaves the core high and comes down to ShardHeight over ShardDrop of flight. */
		double ShardLaunchHeight = 0.0;
		double ShardHeight = 0.0;
		double ShardDrop = 0.0;
		/** Height of the lock mark over its feet. */
		double LockMarkHeight = 0.0;
		/** A message of the fight is not said again before this long. */
		double MessageRepeat = 0.0;
		/**
		 * The body is left out while the camera is this close to its axis and under this height, until the camera is farther than
		 * CameraShowRadius; each of the two states lasts at least CameraHideHold.
		 */
		double CameraHideRadius = 0.0;
		double CameraShowRadius = 0.0;
		double CameraHideHeight = 0.0;
		double CameraHideHold = 0.0;
	};

	/** Lengths of the clips in seconds (the game layer reads them); 0 or less: a single pose. */
	struct FGuardianClipLengths
	{
		double Seconds[GuardianClipCount] = {};
	};

	struct FGuardianClipLayer
	{
		EGuardianClip Clip = EGuardianClip::Awaken;
		double Time = 0.0;
		double Weight = 1.0;
		bool bLooping = false;
	};

	/** The clip to draw and, while it fades in, the one it replaces. */
	struct FGuardianPose
	{
		FGuardianClipLayer Layers[2];
		int32 Count = 1;
	};

	/** Seconds into the clip of an attack at Seconds into the phase (Windup, Strike or Recover), by the clip's own marks. */
	CENIZALOGIC_API double GuardianAttackTime(
		EGuardianPhase Phase, double Seconds, const FGuardianTiming& Timing, const FGuardianClipMarks& Marks, double ClipLength);

	/** Plays the clips the Guardian's phases ask for, in step with them, with a short fade between two. */
	class CENIZALOGIC_API FGuardianAnimator
	{
	public:
		/** Starts over, asleep or wherever Guardian is, with no fade. */
		void Reset(const FGuardianViewParams& InView, const FGuardianClipLengths& InLengths, const FGuardian& Guardian);

		/** One logic step of Dt seconds, after the Guardian's own. */
		void Step(double Dt, const FGuardian& Guardian);

		const FGuardianPose& GetPose() const { return Pose; }

		EGuardianClip GetClip() const { return Pose.Layers[0].Clip; }

	private:
		/** The clip the phase asks for and where in it; OwnClock: the time is the animator's, not the phase's. */
		FGuardianClipLayer Wanted(const FGuardian& Guardian, bool& bOwnClock) const;
		double LengthOf(EGuardianClip Clip) const;

		FGuardianViewParams View;
		FGuardianClipLengths Lengths;
		FGuardianPose Pose;
		double FadeElapsed = 0.0;
		double Clock = 0.0;
		/** Seconds since the last wound; negative with none to show. */
		double HurtTime = -1.0;
		double LastHealth = 0.0;
	};

	/** Light of the core (the material's CoreGlow). */
	CENIZALOGIC_API double GuardianCoreGlow(const FGuardian& Guardian, const FGuardianViewParams& View);

	/** The material's Dissolve: 0 whole, 1 gone. */
	CENIZALOGIC_API double GuardianDissolve(const FGuardian& Guardian, const FGuardianViewParams& View);

	/** True while the armour is seen: worn, or still falling apart at the start of the stagger. */
	CENIZALOGIC_API bool IsGuardianArmorShown(const FGuardian& Guardian, const FGuardianViewParams& View);

	/**
	 * How far the spikes are out of the ground, 0 to 1: they burst out as the strike begins and sink at the end of the
	 * recovery. bGentle ("Reduce motion"): they come up over the whole strike instead of bursting.
	 */
	CENIZALOGIC_API double GuardianSpikeRise(const FGuardian& Guardian, const FGuardianViewParams& View, bool bGentle);

	/** A warning on the ground for the attack under way. */
	struct FGuardianMark
	{
		bool bShown = false;
		/** The harmful part is on. */
		bool bActive = false;
		/** 0 to 1: how much of the warning has gone by. */
		double Progress = 0.0;
		double Opacity = 0.0;
	};

	CENIZALOGIC_API FGuardianMark GetGuardianMark(const FGuardian& Guardian, const FGuardianViewParams& View);

	/** Whether the body is left out of the picture and for how long it has been so. */
	struct FGuardianBodyHide
	{
		bool bHidden = false;
		double Since = UE_BIG_NUMBER;
	};

	/**
	 * True while the camera is inside the Guardian's body (CameraFromFeet: from its feet), where it would show nothing but the
	 * inside of the crystal and not the character. The camera is not moved. It cannot blink: see CameraHideRadius.
	 */
	CENIZALOGIC_API bool UpdateGuardianBodyHide(
		FGuardianBodyHide& State, const FVector& CameraFromFeet, double Dt, const FGuardianViewParams& View);

	/** Height over the ground of a shard that has flown Travelled. */
	CENIZALOGIC_API double GuardianShardHeight(double Travelled, const FGuardianViewParams& View);
} // namespace Ceniza
