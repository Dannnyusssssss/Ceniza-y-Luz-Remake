#pragma once

#include "CoreMinimal.h"

#include "CenizaAbility.h"
#include "CenizaGeometry.h"
#include "CenizaLogicEvent.h"

namespace Ceniza
{
	/** A crystal barrier still standing: the Dash breaks it instead of stopping. */
	struct FDashBarrier
	{
		FName Id;
		FBox2D Area{ForceInit};
	};

	/** What is around the player when it dashes (see BuildObstacles). Cracks do not stop it: it only cannot end on one. */
	struct FDashWorld
	{
		/** Walls and shut gates: it stops at them, without sliding. */
		TConstArrayView<FBox2D> Solids;
		TConstArrayView<FSolidCircle> Circles;
		TConstArrayView<FBox2D> Cracks;
		TConstArrayView<FDashBarrier> Barriers;
		/** Bodies it goes through but never ends inside (a boss): like a crack, it stops short of them instead. */
		TConstArrayView<FSolidCircle> Bodies;
		/** Edge of the zone; ignored if not valid. */
		FBox2D Bounds{ForceInit};
		double PlayerRadius = 0.0;
		/** How far the game layer's own sweep says it can go (scattered rocks and trees); negative or not finite: nowhere. */
		double SweepLimit = TNumericLimits<double>::Max();
	};

	/** Room left between the player and the edge of a crack where a Dash ends, so it never snags on it. */
	inline constexpr double DashCrackGap = 2.0;

	/** A wall touched this closely does not stop a Dash that slides past it or leaves it. */
	inline constexpr double DashWallSkin = 1.0;

	struct FDashPlan
	{
		/** False: it does not start and nothing is spent or broken. */
		bool bStarts = false;
		FVector2D From = FVector2D::ZeroVector;
		FVector2D To = FVector2D::ZeroVector;
		double Distance = 0.0;
		/** Barriers it breaks on the way. */
		TArray<FName, TInlineAllocator<4>> Broken;
	};

	/**
	 * Where a Dash from From toward Direction ends: as far as Params.Distance, stopping short at the first solid, and then back
	 * to the last point whose circle touches no crack. Barriers on the way are broken. Shorter than MinDistance: it does not
	 * start. Direction need not be normalized. No allocation with up to four barriers broken.
	 */
	CENIZALOGIC_API FDashPlan PlanDash(
		const FVector2D& From, const FVector2D& Direction, const FDashWorld& World, const FDashParams& Params);

	/**
	 * The Dash: its wait and the run of a plan. The position is always a point of the planned segment, however long the step,
	 * so it can never cross anything the plan did not.
	 */
	class CENIZALOGIC_API FDash
	{
	public:
		/** False while dashing or waiting, or with a plan that does not start. Reports DashStarted and, for crystal, its events. */
		bool TryStart(const FDashPlan& Plan, const FDashParams& Params, int64 Step, TArray<FLogicEvent>& Events);

		/** Advances Dt seconds: the run and the wait. Reports DashEnded on arriving. */
		void Advance(double Dt, int64 Step, TArray<FLogicEvent>& Events);

		/** Stops where it is (a blow, an obstacle the plan did not know). The wait is kept. FCrackGuard sees to the cracks. */
		void Cancel();

		bool IsDashing() const { return bDashing; }

		const FVector2D& GetPosition() const { return Position; }

		/** Position before the last step: the Dash covered the segment from it to GetPosition. */
		const FVector2D& GetPreviousPosition() const { return Previous; }

		/** 0 to 1 while dashing, else 0. */
		double GetProgress() const;

		/** For the HUD: fraction left (1 just used, 0 ready) and seconds left. */
		const FCooldown& GetCooldown() const { return Cooldown; }

		/** Zone change or falling: not dashing and ready. */
		void Reset();

	private:
		FCooldown Cooldown;
		FVector2D From = FVector2D::ZeroVector;
		FVector2D To = FVector2D::ZeroVector;
		FVector2D Position = FVector2D::ZeroVector;
		FVector2D Previous = FVector2D::ZeroVector;
		double Time = 0.0;
		double Duration = 0.0;
		bool bDashing = false;
	};
} // namespace Ceniza
