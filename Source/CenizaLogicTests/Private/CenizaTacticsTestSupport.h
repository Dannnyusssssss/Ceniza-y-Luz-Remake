#pragma once

#include "CenizaAttackTurns.h"
#include "CenizaCombatTestSupport.h"

/** Fixed numbers and harnesses for the tests of attack turns and tricks. Test data on purpose, like CenizaCombatTestSupport.h. */
namespace CenizaTest
{
	inline Ceniza::FEnemyTactics Tactics()
	{
		Ceniza::FEnemyTactics T;
		T.MaxAttackers = 2;
		T.MaxHeavyAttackers = 1;
		T.WaitDistance = 350.0;
		T.PulseFrontFactor = 0.4;
		T.PulseFrontHalfAngle = 1.22;
		T.WaveMinDistance = 550.0;
		T.WaveCooldown = 4.5;
		T.WaveWindup = 1.05;
		T.WaveRecover = 1.4;
		T.WaveSpeed = 800.0;
		T.WaveRange = 1400.0;
		T.WaveHalfWidth = 70.0;
		T.WaveDamage = 4.0;
		T.FlankMinAngle = 1.22;
		T.FlankMaxAngle = 1.92;
		T.HopTriggerDistance = 350.0;
		T.HopDistance = 300.0;
		T.HopDuration = 0.3;
		T.HopCooldown = 4.0;
		return T;
	}

	inline Ceniza::FEnemyRules TacticalRules()
	{
		Ceniza::FEnemyRules Rules = EnemyRules();
		Rules.Tactics = Tactics();
		return Rules;
	}

	/** Floor for the leap: free or not at all. */
	struct FTestGround : Ceniza::IHopGround
	{
		bool bClear = true;
		virtual bool IsHopClear(int32, const FVector2D&, const FVector2D&) const override { return bClear; }
	};

	/** Several enemies sharing turns, moved in the simplest way (no walls, no bodies). */
	struct FGroup
	{
		Ceniza::FEnemyRules Rules = TacticalRules();
		TArray<Ceniza::FEnemy> Enemies;
		/** Kept where they are (they cannot reach anyone). */
		TArray<bool> Pinned;
		/** Taken out of the world (zone left): no longer in the list. */
		TArray<bool> Removed;
		Ceniza::FEnemyContext Context;
		Ceniza::FRng Rng;
		TArray<Ceniza::FLogicEvent> Events;
		/** Warnings started, as (enemy id, step). */
		TArray<TPair<int32, int64>> Windups;
		int64 StepIndex = 0;
		int32 MostAttackers = 0;
		int32 MostHeavy = 0;

		explicit FGroup(uint64 Seed = 1) : Rng(Seed) { Context.PlayerRadius = 40.0; }

		/** Returns the index; the id is index + 1. */
		int32 Add(const Ceniza::FEnemyParams& Params, const FVector2D& Position, bool bRoaming = false)
		{
			Ceniza::FEnemy& Enemy = Enemies.AddDefaulted_GetRef();
			Enemy.Spawn(Enemies.Num(), Params, Rules, Position, 0.0, bRoaming);
			Pinned.Add(false);
			Removed.Add(false);
			return Enemies.Num() - 1;
		}

		void Tick()
		{
			TArray<Ceniza::FEnemy*, TInlineAllocator<32>> List;
			for (int32 Index = 0; Index < Enemies.Num(); ++Index)
			{
				if (!Removed[Index])
				{
					List.Add(&Enemies[Index]);
				}
			}
			Ceniza::AssignAttackTurns(List, Context, Rules.Tactics, Rng);
			++StepIndex;
			int32 Attackers = 0;
			int32 Heavy = 0;
			for (int32 Index = 0; Index < Enemies.Num(); ++Index)
			{
				if (Removed[Index])
				{
					continue;
				}
				Ceniza::FEnemy& Enemy = Enemies[Index];
				const bool bWasAttacking = Enemy.IsAttacking();
				Ceniza::FEnemyOutput Out;
				Enemy.Step(Ceniza::FixedStepSeconds, Context, Rng, StepIndex, Events, Out);
				if (!bWasAttacking && Enemy.GetPhase() == Ceniza::EEnemyPhase::Windup)
				{
					Windups.Add({Enemy.GetId(), StepIndex});
				}
				if (!Pinned[Index])
				{
					Enemy.SetPosition(Enemy.GetPosition() + Enemy.GetVelocity() * Ceniza::FixedStepSeconds);
				}
				Attackers += Enemy.IsAttacking() ? 1 : 0;
				Heavy += Enemy.IsAttacking() && Enemy.IsHeavy() ? 1 : 0;
			}
			MostAttackers = FMath::Max(MostAttackers, Attackers);
			MostHeavy = FMath::Max(MostHeavy, Heavy);
		}

		void Run(double Seconds)
		{
			for (int32 Index = StepsFor(Seconds); Index > 0; --Index)
			{
				Tick();
			}
		}

		/** Runs until enemy Index is warning; false if it does not within Seconds. */
		bool RunUntilWindup(int32 Index, double Seconds)
		{
			for (int32 Left = StepsFor(Seconds); Left > 0 && Enemies[Index].GetPhase() != Ceniza::EEnemyPhase::Windup; --Left)
			{
				Tick();
			}
			return Enemies[Index].GetPhase() == Ceniza::EEnemyPhase::Windup;
		}

		/** The index of the one attacking, or -1. */
		int32 Attacker() const
		{
			for (int32 Index = 0; Index < Enemies.Num(); ++Index)
			{
				if (!Removed[Index] && Enemies[Index].IsAttacking())
				{
					return Index;
				}
			}
			return INDEX_NONE;
		}

		int32 CountWindups(int32 Index) const
		{
			int32 Count = 0;
			for (const TPair<int32, int64>& Windup : Windups)
			{
				Count += Windup.Key == Enemies[Index].GetId() ? 1 : 0;
			}
			return Count;
		}
	};

	/** A ring of Count enemies of one kind around the origin. */
	inline void AddRing(FGroup& Group, const Ceniza::FEnemyParams& Params, int32 Count, double Radius, double Turn = 0.0)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const double Angle = Turn + UE_DOUBLE_TWO_PI * Index / Count;
			Group.Add(Params, FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
		}
	}
} // namespace CenizaTest
