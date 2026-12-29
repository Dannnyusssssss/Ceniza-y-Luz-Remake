#pragma once

#include "CenizaEnemy.h"
#include "CenizaFixedStep.h"
#include "CenizaPlayerHealth.h"

/** Fixed numbers and a small harness for the combat tests. Test data on purpose: they must not change when the balance data does. */
namespace CenizaTest
{
	inline Ceniza::FEnemyRules EnemyRules()
	{
		Ceniza::FEnemyRules R;
		R.Stagger = 0.35;
		R.KnockbackSpeed = 500.0;
		R.KnockbackDamping = 12.0;
		R.DissolveTime = 0.9;
		R.SpawnTime = 0.8;
		R.LoseInterestFactor = 1.6;
		R.TurnRate = 7.0;
		return R;
	}

	inline Ceniza::FEnemyParams CommonEnemy(const TCHAR* Name, Ceniza::EEnemyBehavior Behavior)
	{
		Ceniza::FEnemyParams P;
		P.Name = FName(Name);
		P.Behavior = Behavior;
		P.bStaggerable = true;
		P.KnockbackTaken = 1.0;
		return P;
	}

	inline Ceniza::FEnemyParams ChargerParams()
	{
		Ceniza::FEnemyParams P = CommonEnemy(TEXT("TestCharger"), Ceniza::EEnemyBehavior::Charger);
		P.MaxHealth = 20.0;
		P.Radius = 45.0;
		P.Speed = 220.0;
		P.DetectRange = 1100.0;
		P.AttackRange = 170.0;
		P.Windup = 0.55;
		P.Active = 0.3;
		P.Recover = 0.8;
		P.Damage = 2.0;
		P.HitRadius = 75.0;
		P.SparksMin = 2;
		P.SparksMax = 3;
		P.LungeSpeed = 600.0;
		return P;
	}

	inline Ceniza::FEnemyParams CirclerParams()
	{
		Ceniza::FEnemyParams P = CommonEnemy(TEXT("TestCircler"), Ceniza::EEnemyBehavior::Circler);
		P.MaxHealth = 34.0;
		P.Radius = 50.0;
		P.Speed = 520.0;
		P.DetectRange = 1400.0;
		P.AttackRange = 460.0;
		P.Windup = 0.42;
		P.Active = 0.32;
		P.Recover = 0.75;
		P.Damage = 3.0;
		P.HitRadius = 80.0;
		P.KnockbackTaken = 0.8;
		P.SparksMin = 3;
		P.SparksMax = 5;
		P.CircleRadius = 400.0;
		P.CircleTimeMin = 1.4;
		P.CircleTimeMax = 2.6;
		P.DashSpeed = 1200.0;
		return P;
	}

	inline Ceniza::FEnemyParams BruteParams()
	{
		Ceniza::FEnemyParams P = CommonEnemy(TEXT("TestBrute"), Ceniza::EEnemyBehavior::Brute);
		P.MaxHealth = 110.0;
		P.Radius = 95.0;
		P.Speed = 150.0;
		P.DetectRange = 1200.0;
		P.AttackRange = 260.0;
		P.Windup = 1.05;
		P.Active = 0.18;
		P.Recover = 1.4;
		P.Damage = 6.0;
		P.HitRadius = 190.0;
		P.bStaggerable = false;
		P.KnockbackTaken = 0.0;
		P.SparksMin = 8;
		P.SparksMax = 12;
		P.SlamReach = 170.0;
		return P;
	}

	inline Ceniza::FEnemyParams ShooterParams()
	{
		Ceniza::FEnemyParams P = CommonEnemy(TEXT("TestShooter"), Ceniza::EEnemyBehavior::Shooter);
		P.MaxHealth = 26.0;
		P.Radius = 45.0;
		P.Speed = 260.0;
		P.DetectRange = 1600.0;
		P.AttackRange = 1200.0;
		P.Windup = 0.8;
		P.Active = 0.1;
		P.Recover = 1.5;
		P.Damage = 3.0;
		P.HitRadius = 0.0;
		P.SparksMin = 3;
		P.SparksMax = 4;
		P.PreferredRangeMin = 600.0;
		P.PreferredRangeMax = 1000.0;
		P.ProjectileSpeed = 550.0;
		P.ProjectileRadius = 32.0;
		P.ProjectileLifetime = 4.0;
		return P;
	}

	inline Ceniza::FHealthParams HealthParams()
	{
		Ceniza::FHealthParams P;
		P.StartHearts = 4;
		P.QuartersPerHeart = 4;
		P.MaxHearts = 20;
		P.InvulnerableAfterHit = 1.0;
		P.KnockbackSpeed = 700.0;
		P.KnockbackTime = 0.22;
		P.ReducedDamageFactor = 0.5;
		return P;
	}

	/** Whole logic steps that Seconds take (rounded up, tolerant of 1/60 sums). */
	inline int32 StepsFor(double Seconds)
	{
		return FMath::CeilToInt(Seconds * Ceniza::FixedStepHz - 1e-6);
	}

	/**
	 * One enemy with the game layer's job done in the simplest way: the body goes where the enemy wants (no walls) and the
	 * new position is given back before the next step. The player stands where Context says.
	 */
	struct FEnemyRun
	{
		Ceniza::FEnemy Enemy;
		Ceniza::FRng Rng;
		Ceniza::FEnemyContext Context;
		Ceniza::FEnemyOutput Out;
		TArray<Ceniza::FLogicEvent> Events;
		FVector2D Position = FVector2D::ZeroVector;
		int64 StepIndex = 0;
		/** Set when an output of the last Tick asked for a strike or a projectile (kept until read, to count them across ticks). */
		int32 Strikes = 0;
		int32 Shots = 0;

		FEnemyRun(const Ceniza::FEnemyParams& Params, const FVector2D& EnemyPos, const FVector2D& PlayerPos, bool bRoaming = false,
			uint64 Seed = 1, const Ceniza::FEnemyRules& Rules = EnemyRules())
			: Rng(Seed), Position(EnemyPos)
		{
			Context.PlayerPos = PlayerPos;
			Context.PlayerRadius = 40.0;
			Enemy.Spawn(1, Params, Rules, EnemyPos, 0.0, bRoaming);
		}

		void Tick()
		{
			Enemy.Step(Ceniza::FixedStepSeconds, Context, Rng, ++StepIndex, Events, Out);
			Strikes += Out.bStrike ? 1 : 0;
			Shots += Out.bFireProjectile ? 1 : 0;
			Position += Enemy.GetVelocity() * Ceniza::FixedStepSeconds;
			Enemy.SetPosition(Position);
		}

		void Tick(int32 Count)
		{
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Tick();
			}
		}

		/** Runs until the phase is Target; returns the steps it took, or -1 if it did not get there in MaxSteps. */
		int32 TickUntil(Ceniza::EEnemyPhase Target, int32 MaxSteps = 1200)
		{
			for (int32 Index = 0; Index < MaxSteps; ++Index)
			{
				if (Enemy.GetPhase() == Target)
				{
					return Index;
				}
				Tick();
			}
			return Enemy.GetPhase() == Target ? MaxSteps : -1;
		}

		/** Runs until the phase is NOT Phase (the steps it spent in it, counting the one that left it). */
		int32 TickWhile(Ceniza::EEnemyPhase Phase, int32 MaxSteps = 1200)
		{
			int32 Count = 0;
			while (Enemy.GetPhase() == Phase && Count < MaxSteps)
			{
				Tick();
				++Count;
			}
			return Count;
		}

		double DistanceToPlayer() const { return FVector2D::Distance(Position, Context.PlayerPos); }

		int32 CountEvents(Ceniza::ELogicEventType Type) const
		{
			int32 Count = 0;
			for (const Ceniza::FLogicEvent& Event : Events)
			{
				Count += Event.Type == Type ? 1 : 0;
			}
			return Count;
		}

		/** Gets past the appearance and leaves the enemy in Chase. */
		void FinishSpawn() { TickWhile(Ceniza::EEnemyPhase::Spawning); }
	};

	inline int32 CountEventsOf(const TArray<Ceniza::FLogicEvent>& Events, Ceniza::ELogicEventType Type)
	{
		int32 Count = 0;
		for (const Ceniza::FLogicEvent& Event : Events)
		{
			Count += Event.Type == Type ? 1 : 0;
		}
		return Count;
	}
} // namespace CenizaTest
