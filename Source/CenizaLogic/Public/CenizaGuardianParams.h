#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** The three attacks of the Guardian of Crystal. */
	enum class EGuardianAttack : uint8
	{
		/** A wide blow in front of it. */
		Sweep,
		/** Spikes that rise from the ground at marked points. */
		Spikes,
		/** A fan of crystal shards. */
		Shards,
	};

	/** "sweep", "spikes" or "shards", as the data writes them. */
	CENIZALOGIC_API bool ParseGuardianAttack(const FString& Text, EGuardianAttack& Out);

	/** What every attack has: times in seconds and damage in quarters of heart. */
	struct FGuardianTiming
	{
		/** Visible warning. */
		double Windup = 0.0;
		/** The blow itself. */
		double Active = 0.0;
		/** Pause after it: the moment to counterattack. */
		double Recover = 0.0;
		double Damage = 0.0;
	};

	struct FGuardianSweep : FGuardianTiming
	{
		double Reach = 0.0;
		/** Radians to each side of where it faces. */
		double HalfArc = 0.0;
	};

	struct FGuardianSpikes : FGuardianTiming
	{
		double Radius = 0.0;
		int32 Count = 0;
		/** How far around the player the other spikes come out. */
		double Spread = 0.0;
		/** And never closer than this to the walls of the room. */
		double EdgeMargin = 0.0;
	};

	struct FGuardianShards : FGuardianTiming
	{
		int32 Count = 0;
		/** Total angle of the fan, in radians. */
		double Arc = 0.0;
		double Speed = 0.0;
		double Radius = 0.0;
		double Lifetime = 0.0;
	};

	/** Most attacks in a pattern and most spikes or shards in one. */
	inline constexpr int32 MaxGuardianPattern = 16;
	inline constexpr int32 MaxGuardianCount = 16;

	/** Fixed steps the player's pace is measured over: the body moves with the frames, unevenly from one step to the next. */
	inline constexpr int32 GuardianPaceSteps = 12;
	/** Faster than this is not running (a Dash, a teleport): the spikes thrown from afar do not lead it. In cm/s. */
	inline constexpr double MaxGuardianLeadSpeed = 700.0;

	/** Everything about the Guardian (Data/Guardian.json). Centimetres, seconds and radians. */
	struct FGuardianParams
	{
		double MaxHealth = 0.0;
		double Radius = 0.0;
		double Speed = 0.0;
		/** Time it takes to wake up when the player enters the room. */
		double Awaken = 0.0;
		/** Wait between attacks in the first stage... */
		double Stalk = 0.0;
		/** ...and in the second. */
		double Stage2Stalk = 0.0;
		/** Either wait lasts at most this many times as long while it cannot get close enough. */
		double StalkMaxFactor = 0.0;
		double StalkTurnRate = 0.0;
		double WindupTurnRate = 0.0;
		/** Share of the warning during which it still turns toward the player. */
		double WindupTrackShare = 0.0;
		/** It stops approaching this far, by the attack that comes next. */
		double SweepApproach = 0.0;
		double RangedApproach = 0.0;
		/** Beyond this the player is far: it comes faster and attacks with the Far pattern. */
		double FarDistance = 0.0;
		double FarSpeed = 0.0;
		/** Wait before an attack from afar. */
		double FarStalk = 0.0;
		/** Spikes thrown from afar are marked where the player will be in this many seconds at the pace it keeps. */
		double FarSpikesLead = 0.0;
		/** Fraction of its health under which the second stage starts. */
		double SecondStageAt = 0.0;
		/** Length of the change of stage: it is seen coming and it does not attack. */
		double Shielding = 0.0;
		double Stagger = 0.0;
		double StaggerDamageFactor = 0.0;
		/** How long it takes to cover itself again after its armour is broken. */
		double ArmorDownTime = 0.0;
		double Dissolve = 0.0;
		/** A Dash that passes this far from its side breaks the armour. */
		double DashHitMargin = 0.0;
		/** Once awake, it only goes back to sleep when the player is this far outside the room (a push at the door is not leaving). */
		double LeaveMargin = 0.0;
		int32 SparksMin = 0;
		int32 SparksMax = 0;
		/** Fixed patterns, repeated in order, so they can be learnt. */
		TArray<EGuardianAttack> Stage1;
		TArray<EGuardianAttack> Stage2;
		/** The same for a player far away, in either stage. It keeps its own place: the other patterns wait. */
		TArray<EGuardianAttack> Far;
		FGuardianSweep Sweep;
		FGuardianSpikes Spikes;
		FGuardianShards Shards;

		const FGuardianTiming& TimingOf(EGuardianAttack Attack) const;
	};

	/** What the player's gear adds when the Dash breaks the armour, in seconds (a talisman). */
	struct FGuardianBreakBonus
	{
		/** Added to the time without armour. */
		double ArmorDown = 0.0;
		/** Added to the stagger of the break. */
		double Stagger = 0.0;
	};

	/** Most enemies the Guardian may have called to its side at once. */
	inline constexpr int32 MaxGuardianSummons = 4;

	/**
	 * The fight around the Guardian (Data/Balance.csv, groups GuardianSeal and GuardianSummon): the barrier that shuts the way in
	 * and the enemies it calls. Everything is off until numbers are given (a zero CloseX or count), which is also what unusable
	 * data leaves.
	 */
	struct FGuardianEncounterParams
	{
		/** The barrier closes once the player is past this X (0: it never does). */
		double CloseX = 0.0;
		/** Share of the health at which it calls again, if nothing it called is left (0: only the change of stage calls). */
		double SecondAt = 0.0;
		/** Share of their health the called enemies have. */
		double HealthFactor = 1.0;
		int32 Brumillas = 0;
		int32 Acechadores = 0;
		/** Most of them in play at once. */
		int32 MaxActive = 0;
		/** None appears nearer to the player than this, in cm. */
		double MinPlayerDistance = 0.0;
	};

	/** Checks every number against its range (NaN and infinities fail). One message per problem; true if there is none. */
	CENIZALOGIC_API bool ValidateGuardian(const FGuardianParams& Params, TArray<FString>& OutErrors);

	/** The same for the barrier and the called enemies. */
	CENIZALOGIC_API bool ValidateGuardianEncounter(const FGuardianEncounterParams& Params, TArray<FString>& OutErrors);
} // namespace Ceniza
