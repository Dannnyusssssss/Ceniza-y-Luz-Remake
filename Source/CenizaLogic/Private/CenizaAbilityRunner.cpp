#include "CenizaAbilityRunner.h"

#include "CenizaGeometry.h"
#include "CenizaWorld.h"

namespace Ceniza
{
	void FAbilityRunner::Enter(const FGameCatalog& Catalog, FName InZone, const FProgress& Progress, const FVector2D& Start)
	{
		Zone = InZone;
		Seal = FBox2D(ForceInit);
		Refresh(Catalog, Progress);
		Reset(Start);
	}

	void FAbilityRunner::Refresh(const FGameCatalog& Catalog, const FProgress& Progress)
	{
		BuildObstacles(Catalog, Zone, Progress, Obstacles);
		AddSeal();
	}

	void FAbilityRunner::SetSeal(const FBox2D& Area)
	{
		const FBox2D Next = IsUsableBox(Area) ? Area : FBox2D(ForceInit);
		if (Next.bIsValid == Seal.bIsValid && (!Next.bIsValid || Next == Seal))
		{
			return;
		}
		if (Seal.bIsValid)
		{
			Obstacles.Solids.RemoveSingle(Seal);
			Obstacles.AllSolids.RemoveSingle(Seal);
		}
		Seal = Next;
		AddSeal();
	}

	void FAbilityRunner::AddSeal()
	{
		if (Seal.bIsValid)
		{
			Obstacles.Solids.Add(Seal);
			Obstacles.AllSolids.Add(Seal);
		}
	}

	void FAbilityRunner::Reset(const FVector2D& Start)
	{
		Pulse.Reset();
		Dash.Reset();
		Guard.Reset(Start);
	}

	FAbilityStart FAbilityRunner::TryStart(const FGameCatalog& Catalog, FProgress& Progress, const FAbilityIntent& Intent,
		const FVector2D& Position, TConstArrayView<FPulseTarget> Targets, FDashSweep Sweep, int64 Step, TArray<FLogicEvent>& Events)
	{
		FAbilityStart Out;
		Out.Yaw = Intent.FacingYaw;
		if (!Intent.bFree || Dash.IsDashing() || !IsFinitePoint(Position))
		{
			return Out;
		}
		if (Intent.bPulse && Progress.HasAbility(AbilityIds::Pulse))
		{
			const FPulseAim Aim = AimPulse(Position, Intent.ViewYaw, Intent.Locked, Targets, Obstacles.AllSolids, Catalog.Pulse);
			if (Pulse.TryFire(Position, Aim.Yaw, Intent.DamageFactor, Catalog.Pulse, Step, Events, Intent.Charges))
			{
				Out.bPulse = true;
				Out.Yaw = Aim.Yaw;
			}
		}
		if (Intent.bDash && Progress.HasAbility(AbilityIds::Dash) && Dash.GetCooldown().IsReady())
		{
			const FVector2D Facing(FMath::Cos(Intent.FacingYaw), FMath::Sin(Intent.FacingYaw));
			const FVector2D Direction = Intent.Push.IsNearlyZero() ? Facing : Intent.Push.GetSafeNormal();
			FDashWorld World = Obstacles.DashWorld();
			if (Intent.Body)
			{
				World.Bodies = MakeArrayView(Intent.Body, 1);
			}
			World.SweepLimit = Sweep(Position, Direction, Catalog.Dash.Distance);
			const FDashPlan Plan = PlanDash(Position, Direction, World, Catalog.Dash);
			if (Dash.TryStart(Plan, Catalog.Dash, Step, Events))
			{
				Out.bDash = true;
				Out.Yaw = FMath::Atan2(Direction.Y, Direction.X);
				Out.DashFrom = Plan.From;
				Out.DashTo = Plan.To;
				if (!Plan.Broken.IsEmpty())
				{
					TArray<FName> Opened;
					ShatterGates(Progress, Catalog, Plan.Broken, Opened);
					Out.Broken.Append(Opened);
					Refresh(Catalog, Progress);
				}
			}
		}
		return Out;
	}

	void FAbilityRunner::Advance(double Dt, const FGameCatalog& Catalog, TConstArrayView<FPulseTarget> Targets, int64 Step,
		TArray<FLogicEvent>& Events, TArray<FPulseHit>& OutHits)
	{
		Pulse.Advance(Dt, Catalog.Pulse, Obstacles.AllSolids, Targets, Step, Events, OutHits);
		Dash.Advance(Dt, Step, Events);
	}

	FVector2D FAbilityRunner::FilterWalk(const FVector2D& Position, const FVector2D& Velocity, double Dt) const
	{
		if (Obstacles.Cracks.IsEmpty() || Velocity.IsZero() || !(Dt > 0.0))
		{
			return Velocity;
		}
		// A hair narrower than the body: the engine stops it first, and grazing the edge never holds the walk along it.
		FCrackWorld World = Obstacles.CrackWorld();
		World.PlayerRadius = FMath::Max(World.PlayerRadius - FCrackGuard::Tolerance, 0.0);
		const FVector2D Wanted = Position + Velocity * Dt;
		const FVector2D To = BlockWalkAtCracks(Position, Wanted, World);
		return To.Equals(Wanted, UE_DOUBLE_KINDA_SMALL_NUMBER) ? Velocity : (To - Position) / Dt;
	}

	bool FAbilityRunner::GuardCrack(const FVector2D& Position, const FVector2D& Fallback, FVector2D& OutReturn)
	{
		return !Obstacles.Cracks.IsEmpty() && Guard.Update(Position, Dash.IsDashing(), Obstacles.CrackWorld(), Fallback, OutReturn);
	}
} // namespace Ceniza
