#pragma once

#include "CenizaGuardianEncounter.h"
#include "CenizaGuardianTestFight.h"

#if WITH_DEV_AUTOMATION_TESTS

/** The fight with the barrier and the called enemies, in the test room (x 300 to 1500, y -800 to 800, the boss at 1000). */
namespace CenizaAbilityTest
{
	/** A doorway just outside the room (x 215 to 295) and the line past which it shuts. */
	inline FBox2D SiegeDoor()
	{
		return Box(255.0, 0.0, 40.0, 300.0);
	}

	inline FGuardianEncounterParams SiegeNumbers()
	{
		FGuardianEncounterParams P;
		P.CloseX = 340.0;
		P.SecondAt = 0.35;
		P.HealthFactor = 0.5;
		P.Brumillas = 1;
		P.Acechadores = 1;
		P.MaxActive = 2;
		P.MinPlayerDistance = 400.0;
		return P;
	}

	/** Does the job of the game layer: counts the called enemies and forgets them when they are dismissed. */
	struct FSiege
	{
		FFight Fight;
		FGuardianEncounter Encounter;
		FGuardianEncounterOutput Out;
		TArray<FGuardianSummonOrder> Called;
		int32 Alive = 0;
		int32 Dismissals = 0;
		bool bPlayerAlive = true;
		/** What the world answers about a spot; null: every one is clear. */
		TFunction<bool(const FVector2D&)> Floor;

		explicit FSiege(const FGuardianEncounterParams& Params = SiegeNumbers(), uint64 Seed = 7)
		{
			const FGameCatalog Catalog = MakeAbilityCatalog();
			Encounter.Setup(Params, Catalog.BossRooms[0].Area, SiegeDoor(), BossId, Seed);
		}

		bool IsClear(const FVector2D& Spot) const { return !Floor || Floor(Spot); }

		void Apply()
		{
			if (Out.bDismiss)
			{
				++Dismissals;
				Alive = 0;
			}
			for (const FGuardianSummonOrder& Order : Out.Summons)
			{
				Called.Add(Order);
				++Alive;
			}
		}

		void Tick()
		{
			Fight.Tick(bPlayerAlive);
			const FGuardianEncounterInput In{Fight.Player, 40.0, bPlayerAlive, Alive};
			Encounter.Step(Fight.Boss, In, [this](FName, const FVector2D& Spot) { return IsClear(Spot); }, Fight.Step, Fight.Events, Out);
			Apply();
		}

		void Run(double Seconds)
		{
			for (int32 Index = 0; Index < FMath::RoundToInt32(Seconds / TestDt); ++Index)
			{
				Tick();
			}
		}

		bool RunUntil(EGuardianPhase Phase, double Limit = 60.0)
		{
			for (int32 Index = 0; Index < FMath::RoundToInt32(Limit / TestDt); ++Index)
			{
				if (Fight.Boss.GetPhase() == Phase)
				{
					return true;
				}
				Tick();
			}
			return false;
		}

		/** A blow that leaves it at this much health (armour off), and the step that follows. */
		void HitDownTo(double Health)
		{
			// A stagger makes blows count more: the blow is made so that it lands exactly there.
			const double Factor = Fight.Boss.GetPhase() == EGuardianPhase::Stagger ? Fight.Boss.GetParams().StaggerDamageFactor : 1.0;
			Fight.Hit((Fight.Boss.GetHealth() - Health) / Factor);
			Tick();
		}

		/** Awake, sealed and past the change of stage, with the armour on. */
		bool ToSecondStage()
		{
			if (!RunUntil(EGuardianPhase::Stalk))
			{
				return false;
			}
			HitDownTo(200.0);
			return Fight.Boss.GetStage() == 2 && RunUntil(EGuardianPhase::Stalk);
		}

		/** Breaks the armour and takes it down to Health. */
		bool BreakAndHitDownTo(double Health)
		{
			if (!Fight.BreakArmor())
			{
				return false;
			}
			HitDownTo(Health);
			return true;
		}

		int32 Count(ELogicEventType Type) const { return Fight.Count(Type); }
	};
} // namespace CenizaAbilityTest

#endif // WITH_DEV_AUTOMATION_TESTS
