#include "CenizaFightArena.h"

#include "CenizaGuardianEncounter.h"

#if WITH_DEV_AUTOMATION_TESTS

/* The simulated fight against the Guardian, with or without what it calls. */

using namespace Ceniza;

namespace CenizaFightSim
{
	namespace
	{
		/** The player turns to a called enemy this close, and dashes at the armour from this close. */
		constexpr double SummonReach = 450.0;
		constexpr double DashReach = 500.0;
		constexpr int32 BossId = 900;
	} // namespace

	FResult FightGuardian(const FSimData& Data, int32 Temple, EStyle Style, bool bSummons, uint64 Seed)
	{
		FResult Result;
		const FGameCatalog& Catalog = Data.Catalog;
		const FBossRoomDef* Room = Catalog.FindBossRoom(BossIds::Guardian);
		if (!Room)
		{
			return Result;
		}
		FArena Arena(Data, Seed);
		FGuardian Boss;
		Boss.Setup(Catalog.Guardian, *Room, false, BossId);
		FGuardianEncounter Encounter;
		Encounter.Setup(Catalog.Encounter, Room->Area, FindBossDoor(Catalog, *Room), BossId, Seed);
		const FBox2D Floor = Room->Area.ExpandBy(-Catalog.PlayerRadius);
		FSimPlayer Player(Data, Style, Temple, FVector2D(Floor.Min.X + 100.0, Room->Position.Y));
		TArray<FEnemy> Called;
		Called.Reserve(16);
		TArray<FEnemy*> Enemies;
		FGuardianOutput Out;
		FGuardianEncounterOutput Orders;
		FClock Clock;
		for (int32 Step = 1; Step <= CapSteps && !Result.bWon && !Clock.IsStuck(Step); ++Step)
		{
			Arena.Events.Reset();
			Enemies.Reset();
			FEnemy* Near = nullptr;
			int32 Alive = 0;
			for (FEnemy& Enemy : Called)
			{
				Enemies.Add(&Enemy);
				if (!Enemy.IsAlive())
				{
					continue;
				}
				++Alive;
				const double Distance = FVector2D::Distance(Enemy.GetPosition(), Player.Position);
				if (Enemy.IsHittable() && Distance <= SummonReach &&
					(!Near || Distance < FVector2D::Distance(Near->GetPosition(), Player.Position)))
				{
					Near = &Enemy;
				}
			}

			const double Radius = Catalog.Guardian.Radius;
			FSight Sight = Near ? FSight{Near->GetPosition(), Near->GetParams().Radius, true}
								: FSight{Boss.GetPosition(), Radius, Boss.IsHittable(), Boss.IsArmored()};
			for (const FEnemy& Enemy : Called)
			{
				Arena.Sense(Enemy, Player, Sight);
			}
			Arena.SenseShots(Player, Sight);
			const double BossDistance = FVector2D::Distance(Boss.GetPosition(), Player.Position);
			const EGuardianAttack Attack = Boss.GetAttack();
			bool bInTheWay = Attack == EGuardianAttack::Sweep && BossDistance <= Catalog.Guardian.Sweep.Reach;
			for (const FVector2D& Spike : Boss.GetSpikes())
			{
				bInTheWay |= FVector2D::Distance(Spike, Player.Position) <= Catalog.Guardian.Spikes.Radius;
			}
			if (bInTheWay && Boss.GetPhase() == EGuardianPhase::Windup)
			{
				const double Windup = Attack == EGuardianAttack::Sweep ? Catalog.Guardian.Sweep.Windup : Catalog.Guardian.Spikes.Windup;
				const double Left = (1.0 - Boss.GetWindupProgress()) * Windup;
				Sight.bWarned |= Left <= Caution;
				Sight.bNow |= Left <= Lead;
			}
			Sight.bWarned |= bInTheWay && Boss.GetPhase() == EGuardianPhase::Strike;

			if (Player.UsesBlade() && Boss.IsArmored() && Boss.IsHittable() && Player.Dash.GetCooldown().IsReady() &&
				!Player.Motion.GetDodge().IsDodging() && BossDistance <= DashReach)
			{
				const FSolidCircle Body{Boss.GetPosition(), Radius};
				FDashWorld World;
				World.Bounds = Room->Area;
				World.PlayerRadius = Catalog.PlayerRadius;
				World.Bodies = MakeArrayView(&Body, 1);
				const FVector2D Way = Boss.GetPosition() - Player.Position;
				if (Player.Dash.TryStart(PlanDash(Player.Position, Way, World, Catalog.Dash), Catalog.Dash, Step, Arena.Events))
				{
					Player.Motion.Interrupt(FMath::Atan2(Way.Y, Way.X));
				}
			}
			const bool bDashing = Player.Dash.IsDashing();

			Arena.ListTargets(Enemies);
			if (Boss.IsActive() && Boss.GetPhase() != EGuardianPhase::Dying)
			{
				Arena.Targets.Add({BossId, EPulseTargetKind::Boss, Boss.GetPosition(), Radius});
			}
			const int32 Dodges = Player.PerfectDodges;
			const bool bFighting = Boss.IsActive() && Boss.GetPhase() != EGuardianPhase::Dying;
			Player.Step(Sight, {Alive > 0, false, bFighting}, Arena.Targets, Step, bDashing);
			Player.Dash.Advance(Dt, Step, Arena.Events);
			if (bDashing)
			{
				Player.Position = Player.Dash.GetPosition();
				Boss.NotifyDash(Player.Dash.GetPreviousPosition(), Player.Position, Step, Arena.Events);
			}
			else
			{
				Player.KeepOutOf(Boss.GetPosition(), Radius);
			}
			Player.Position.X = FMath::Clamp(Player.Position.X, Floor.Min.X, Floor.Max.X);
			// Behind the barrier there is no way back.
			const FBox2D Seal = Encounter.GetSealArea();
			if (Seal.bIsValid)
			{
				Player.Position.X = FMath::Max(Player.Position.X, Seal.Max.X + Catalog.PlayerRadius);
			}
			Player.Position.Y = FMath::Clamp(Player.Position.Y, Floor.Min.Y, Floor.Max.Y);

			Arena.Harm(Player, Enemies, &Boss, Step, Clock, Result);
			if (Boss.GetHealth() <= 0.0)
			{
				Result.bWon = true;
				Result.Seconds = Clock.SecondsAt(Step);
				Result.Total = Step * Dt + Clock.Frozen;
				break;
			}

			FVector2D Origin;
			const bool bDodge = Player.Kit.GetDodgeOrigin(Origin);
			Boss.Step(Dt, Player.Position, true, Step, Arena.Events, Out, bDodge ? &Origin : nullptr);
			if (Out.bStrike)
			{
				Player.TakeBlow(Out.Strike.Damage, Out.Strike.From, Out.Strike.Attack, Step);
			}
			if (Out.bNearMiss)
			{
				Player.Dodged(Out.Strike.Attack, Step);
			}
			for (const FProjectileSpawn& Shot : Out.Projectiles)
			{
				Arena.Shots.Spawn(Shot);
			}
			if (bSummons)
			{
				const FGuardianEncounterInput In{Player.Position, Catalog.PlayerRadius, true, Alive};
				Encounter.Step(
					Boss, In, [&Floor](FName, const FVector2D& Spot) { return Floor.IsInside(Spot); }, Step, Arena.Events, Orders);
				for (const FGuardianSummonOrder& Order : Orders.Summons)
				{
					if (const FEnemyParams* Params = Data.Find(Order.Kind))
					{
						FEnemy& Enemy = Called.AddDefaulted_GetRef();
						Enemy.Spawn(Called.Num(), *Params, Data.Rules, Order.Position, Order.Yaw, false, Order.HealthFactor);
						Enemy.MarkSummoned();
						Enemies.Add(&Enemy);
						++Result.Summoned;
					}
				}
			}
			Arena.StepEnemies(Player, Enemies, Step);
			Arena.Fly(Player, Step);
			Clock.Freeze((Player.PerfectDodges - Dodges) * Catalog.Kit.PerfectDodge.HitStop);
		}
		Result.Blows = Player.Blows;
		Result.PerfectDodges = Player.PerfectDodges;
		return Result;
	}
} // namespace CenizaFightSim

#endif // WITH_DEV_AUTOMATION_TESTS
