#pragma once

#include "CenizaAbilityTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

/** A fight against the Guardian in the test room, shared by its tests. */
namespace CenizaAbilityTest
{
	constexpr int32 BossId = 900;

	struct FFight
	{
		FGuardian Boss;
		FRng Rng{20261225};
		TArray<FLogicEvent> Events;
		FGuardianOutput Out;
		FVector2D Player = FVector2D(500.0, 0.0);
		int64 Step = 0;
		int32 NextSwing = 1;
		int32 Strikes = 0;
		int32 Shards = 0;

		FFight()
		{
			const FGameCatalog Catalog = MakeAbilityCatalog();
			Boss.Setup(Catalog.Guardian, Catalog.BossRooms[0], false, BossId);
		}

		void Tick(bool bAlive = true)
		{
			Boss.Step(TestDt, Player, bAlive, ++Step, Events, Out);
			Strikes += Out.bStrike ? 1 : 0;
			Shards += Out.Projectiles.Num();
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
				if (Boss.GetPhase() == Phase)
				{
					return true;
				}
				Tick();
			}
			return false;
		}

		double Hit(double Damage) { return Boss.ReceiveHit(NextSwing++, Damage, Rng, Step, Events); }

		int32 Count(ELogicEventType Type) const { return CountEvents(Events, Type); }

		/** Wakes it and takes it to the second stage, armour on and able to be hit. */
		bool ToSecondStage()
		{
			if (!RunUntil(EGuardianPhase::Stalk))
			{
				return false;
			}
			Hit(Boss.GetHealth() - 200.0);
			return Boss.GetStage() == 2 && RunUntil(EGuardianPhase::Stalk);
		}

		bool BreakArmor()
		{
			const FVector2D At = Boss.GetPosition();
			return Boss.NotifyDash(At + FVector2D(-300.0, 150.0), At + FVector2D(300.0, 150.0), Step, Events);
		}
	};
} // namespace CenizaAbilityTest

#endif // WITH_DEV_AUTOMATION_TESTS
