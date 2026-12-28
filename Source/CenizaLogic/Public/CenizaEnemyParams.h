#pragma once

#include "CoreMinimal.h"

#include "CenizaRng.h"

namespace Ceniza
{
	/** How an enemy decides to move and attack (the Behavior column of Data/Enemies.csv). */
	enum class EEnemyBehavior : uint8
	{
		/** Walks up to the player and lunges (Brumilla). */
		Charger,
		/** Circles at a distance for a random time, then dashes in (Acechador). */
		Circler,
		/** Slow; a slam at a point ahead of it that cannot be interrupted (Coloso). */
		Brute,
		/** Keeps a preferred distance and fires a slow projectile (Tirador). */
		Shooter,
	};

	/**
	 * Numbers of one kind of enemy: one row of Data/Enemies.csv, field by field with the same names (NameKey and the colours
	 * are for the game layer). Distances in cm, speeds in cm/s, times in seconds, damage in quarters of heart.
	 */
	struct FEnemyParams
	{
		FName Name;
		EEnemyBehavior Behavior = EEnemyBehavior::Charger;
		double MaxHealth = 0.0;
		/** Collision radius. */
		double Radius = 0.0;
		/** Speed when chasing or placing itself. */
		double Speed = 0.0;
		/** Sees the player from this distance. */
		double DetectRange = 0.0;
		/** Starts the attack warning from this distance. */
		double AttackRange = 0.0;
		/** Warning before the attack, then the harmful part, then the pause that lets the player counterattack. */
		double Windup = 0.0;
		double Active = 0.0;
		/** Seconds into Active before the blow can hurt: when it visibly lands. 0 = from the start. */
		double ImpactDelay = 0.0;
		double Recover = 0.0;
		double Damage = 0.0;
		/** Radius of the harmful area around the hit point. 0 = the attack does not hurt by contact (the Shooter). */
		double HitRadius = 0.0;
		/** A hit interrupts it. */
		bool bStaggerable = true;
		/** Fraction of the push it takes when hit (0 = immovable). */
		double KnockbackTaken = 1.0;
		/** Sparks it drops when defeated, inclusive range. */
		int32 SparksMin = 0;
		int32 SparksMax = 0;
		/** Charger: speed of the lunge. */
		double LungeSpeed = 0.0;
		/** Circler: distance kept while circling, how long it circles (random in [min, max]) and the speed of the dash. */
		double CircleRadius = 0.0;
		double CircleTimeMin = 0.0;
		double CircleTimeMax = 0.0;
		double DashSpeed = 0.0;
		/** Brute: how far ahead of its body the slam lands. */
		double SlamReach = 0.0;
		/** Shooter: the distance it tries to keep from the player ([min, max]) and its projectile. */
		double PreferredRangeMin = 0.0;
		double PreferredRangeMax = 0.0;
		double ProjectileSpeed = 0.0;
		double ProjectileRadius = 0.0;
		double ProjectileLifetime = 0.0;
	};

	/**
	 * Rules common to every enemy (Data/Balance.csv, group Enemy). The defaults are the shipped values: the game layer reads the data
	 * and keeps these when a number there is unusable, so a default-built set is always valid.
	 */
	struct FEnemyRules
	{
		/** How long a hit interrupts an enemy that can be interrupted. */
		double Stagger = 0.35;
		/** Push speed when hit, in cm/s; it brakes at KnockbackDamping (per second, exponential). */
		double KnockbackSpeed = 500.0;
		double KnockbackDamping = 12.0;
		/** Time a defeated enemy takes to fade into ash. */
		double DissolveTime = 0.9;
		/** Time an enemy that appears takes to start acting. */
		double SpawnTime = 0.8;
		/** A roaming enemy loses the player from sight beyond DetectRange times this. */
		double LoseInterestFactor = 1.6;
		/** Most the enemy turns toward the player, in rad/s. */
		double TurnRate = 7.0;
		/* How the behaviours move (ported from the web version). */
		/** Charger and Brute stop approaching at this fraction of their AttackRange. */
		double ApproachKeepFraction = 0.8;
		/** Circler: speed while circling, as a fraction of Speed. */
		double CircleSpeedFactor = 0.75;
		/** Circler: starts circling when it is within CircleRadius plus this (cm). */
		double CircleEnterMargin = 100.0;
		/** Circler: distance (cm) over which it corrects toward CircleRadius while circling. */
		double CircleSmoothing = 150.0;
		/** Circler: beyond CircleRadius times this it gives up circling and chases. */
		double CircleBreakFactor = 2.2;
		/** Circler: after an attack it keeps circling if the player is within CircleRadius times this. */
		double CircleResumeFactor = 1.8;
		/** Shooter: seconds in place at its distance before it starts aiming. */
		double ShooterAimDelay = 0.4;
		/** The push stops below this speed (cm/s). */
		double KnockbackStopSpeed = 5.0;
		/** Shooter: the projectile appears this far (cm) beyond the edge of its body. */
		double MuzzleGap = 20.0;
		/** Game layer: share of DissolveTime and SpawnTime a fade takes with "Reduce motion" or "Reduce flashing" (softer and shorter). */
		double ReducedFadeShare = 0.5;
	};

	/** Reads a Behavior cell of the CSV ("Charger", "Circler", "Brute", "Shooter"; case and spaces around do not matter). */
	CENIZALOGIC_API bool TryParseEnemyBehavior(const FString& Text, EEnemyBehavior& OutBehavior);

	/** True if the numbers make sense for the logic: finite, positive where needed, ranges in order, those of the behavior present. */
	CENIZALOGIC_API bool IsEnemyParamsValid(const FEnemyParams& Params);

	CENIZALOGIC_API bool IsEnemyRulesValid(const FEnemyRules& Rules);

	/** Sparks a defeated enemy drops: uniform in [SparksMin, SparksMax] (SparksMin if the range is reversed; never negative). */
	CENIZALOGIC_API int32 RollSparkCount(const FEnemyParams& Params, FRng& Rng);
} // namespace Ceniza
