#pragma once

#include "CoreMinimal.h"

#include "CenizaGeometry.h"

namespace Ceniza
{
	/** The ground around the player, for the cracks. */
	struct FCrackWorld
	{
		TConstArrayView<FBox2D> Cracks;
		/** Walls and shut gates, crystal included. */
		TConstArrayView<FBox2D> Solids;
		double PlayerRadius = 0.0;
	};

	/** True if the player can stand there: over no crack and inside no wall. */
	CENIZALOGIC_API bool IsStandable(const FVector2D& Position, const FCrackWorld& World);

	/**
	 * Cracks shut the way on foot: where a walking step from From to To may end. It keeps the part of the step that stays off
	 * the cracks (sliding along the edge), or From.
	 */
	CENIZALOGIC_API FVector2D BlockWalkAtCracks(const FVector2D& From, const FVector2D& To, const FCrackWorld& World);

	/**
	 * Safety net for the cracks: remembers the last safe edge and, if anything leaves the player on a crack (a push, a Dash cut
	 * short, a loaded game), says where to put it back. It only answers a position: life and items are never touched.
	 */
	class CENIZALOGIC_API FCrackGuard
	{
	public:
		/** A new zone or coming back: Start (an arrival point) is the first safe place. */
		void Reset(const FVector2D& Start);

		/**
		 * One step with the player at Position. True if it is over a crack and must go to OutReturn: the last safe place that is
		 * still standable with no shut gate between, else the nearest edge of the crack, else Fallback (the arrival point of
		 * the zone). Never while dashing: the Dash is allowed over cracks.
		 */
		bool Update(const FVector2D& Position, bool bDashing, const FCrackWorld& World, const FVector2D& Fallback, FVector2D& OutReturn);

		/** How many safe places are remembered. */
		static constexpr int32 HistorySize = 8;
		/** A place is remembered as safe this far inside solid ground, in cm... */
		static constexpr double SafeMargin = 20.0;
		/** ...one more is stored every so far... */
		static constexpr double HistorySpacing = 100.0;
		/** ...and the player is taken back only once it overlaps a crack by more than this. */
		static constexpr double Tolerance = 5.0;

	private:
		void Record(const FVector2D& Position, const FCrackWorld& World);
		bool FindReturn(const FVector2D& Position, const FCrackWorld& World, FVector2D& OutReturn) const;

		/** Ring of older safe places. */
		FVector2D History[HistorySize];
		FVector2D Latest = FVector2D::ZeroVector;
		int32 Count = 0;
		int32 Next = 0;
		bool bHasLatest = false;
	};
} // namespace Ceniza
