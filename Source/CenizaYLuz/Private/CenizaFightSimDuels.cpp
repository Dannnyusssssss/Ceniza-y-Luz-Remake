#include "CenizaFightArena.h"

#if WITH_DEV_AUTOMATION_TESTS

/* The simulated fight against one enemy alone. */

using namespace Ceniza;

namespace CenizaFightSim
{
	namespace
	{
		constexpr double StartDistance = 600.0;
	} // namespace

	FResult FightEnemy(const FSimData& Data, FName Kind, int32 Temple, EStyle Style, uint64 Seed)
	{
		FResult Result;
		const FEnemyParams* Params = Data.Find(Kind);
		if (!Params)
		{
			return Result;
		}
		FArena Arena(Data, Seed);
		FEnemy Enemy;
		Enemy.Spawn(1, *Params, Data.Rules, FVector2D(StartDistance, 0.0), UE_DOUBLE_PI, false);
		FSimPlayer Player(Data, Style, Temple, FVector2D::ZeroVector);
		const TArray<FEnemy*> Enemies = {&Enemy};
		FClock Clock;
		// It rises before the fight starts: the player meets it standing.
		int32 Begin = 0;
		while (Enemy.GetPhase() == EEnemyPhase::Spawning && Begin < CapSteps)
		{
			Arena.StepEnemies(Player, Enemies, ++Begin);
		}
		Clock.Last = Begin;
		for (int32 Step = Begin + 1; Step <= CapSteps && !Result.bWon && !Clock.IsStuck(Step); ++Step)
		{
			Arena.Events.Reset();
			FSight Sight{Enemy.GetPosition(), Params->Radius, Enemy.IsHittable()};
			Arena.Sense(Enemy, Player, Sight);
			Arena.SenseShots(Player, Sight);
			Arena.ListTargets(Enemies);
			const int32 Dodges = Player.PerfectDodges;
			Player.Step(Sight, {Enemy.IsAlerted(), false, false}, Arena.Targets, Step);
			Player.KeepOutOf(Enemy.GetPosition(), Params->Radius);
			Arena.Harm(Player, Enemies, nullptr, Step, Clock, Result);
			if (!Enemy.IsAlive())
			{
				Result.bWon = true;
				Result.Seconds = Clock.SecondsAt(Step);
				Result.Total = (Step - Begin) * Dt + Clock.Frozen;
				break;
			}
			Arena.StepEnemies(Player, Enemies, Step);
			Arena.Fly(Player, Step);
			Clock.Freeze((Player.PerfectDodges - Dodges) * Data.Catalog.Kit.PerfectDodge.HitStop);
		}
		Result.Blows = Player.Blows;
		Result.PerfectDodges = Player.PerfectDodges;
		return Result;
	}
} // namespace CenizaFightSim

#endif // WITH_DEV_AUTOMATION_TESTS
