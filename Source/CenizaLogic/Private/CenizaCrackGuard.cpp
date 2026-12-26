#include "CenizaCrackGuard.h"

namespace Ceniza
{
	namespace
	{
		bool OverCrack(const FVector2D& Position, const FCrackWorld& World, double Radius)
		{
			// A player without size is over a crack when inside it.
			for (const FBox2D& Crack : World.Cracks)
			{
				if (IsUsableBox(Crack) && (Radius > 0.0 ? DistanceToBox(Position, Crack) < Radius : Crack.IsInside(Position)))
				{
					return true;
				}
			}
			return false;
		}

		/** A place to be put back on: off the cracks and the walls, and with no wall or shut gate between it and Position. */
		bool IsValidReturn(const FVector2D& Candidate, const FVector2D& Position, const FCrackWorld& World)
		{
			const double Radius = FMath::Max(World.PlayerRadius - FCrackGuard::Tolerance, 0.0);
			return IsFinitePoint(Candidate) && !OverCrack(Candidate, World, Radius) &&
				   !CircleOverlapsAny(Candidate, Radius, World.Solids) && !IsLineBlocked(Position, Candidate, World.Solids);
		}
	} // namespace

	bool IsStandable(const FVector2D& Position, const FCrackWorld& World)
	{
		const double Radius = FMath::Max(World.PlayerRadius - FCrackGuard::Tolerance, 0.0);
		return IsFinitePoint(Position) && !OverCrack(Position, World, Radius) && !CircleOverlapsAny(Position, Radius, World.Solids);
	}

	FVector2D BlockWalkAtCracks(const FVector2D& From, const FVector2D& To, const FCrackWorld& World)
	{
		if (!IsFinitePoint(To) || !IsFinitePoint(From))
		{
			return From;
		}
		// Sampled by half a radius so a long step cannot jump a narrow crack.
		const double Reach = FMath::Max(World.PlayerRadius * 0.5, 1.0);
		const int32 Steps = FMath::Clamp(FMath::CeilToInt32(FVector2D::Distance(From, To) / Reach), 1, 1024);
		const FVector2D Delta = (To - From) / Steps;
		FVector2D Position = From;
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			const FVector2D Options[] = {Position + Delta, Position + FVector2D(Delta.X, 0.0), Position + FVector2D(0.0, Delta.Y)};
			for (const FVector2D& Option : Options)
			{
				if (!OverCrack(Option, World, World.PlayerRadius))
				{
					Position = Option;
					break;
				}
			}
		}
		return Position;
	}

	void FCrackGuard::Reset(const FVector2D& Start)
	{
		Count = 0;
		Next = 0;
		bHasLatest = IsFinitePoint(Start);
		Latest = bHasLatest ? Start : FVector2D::ZeroVector;
	}

	bool FCrackGuard::Update(
		const FVector2D& Position, bool bDashing, const FCrackWorld& World, const FVector2D& Fallback, FVector2D& OutReturn)
	{
		if (bDashing)
		{
			return false;
		}
		if (IsFinitePoint(Position) && !OverCrack(Position, World, FMath::Max(World.PlayerRadius - Tolerance, 0.0)))
		{
			Record(Position, World);
			return false;
		}
		if (!FindReturn(Position, World, OutReturn))
		{
			OutReturn = Fallback;
		}
		return true;
	}

	void FCrackGuard::Record(const FVector2D& Position, const FCrackWorld& World)
	{
		if (OverCrack(Position, World, World.PlayerRadius + SafeMargin) ||
			CircleOverlapsAny(Position, FMath::Max(World.PlayerRadius - Tolerance, 0.0), World.Solids))
		{
			return;
		}
		Latest = Position;
		bHasLatest = true;
		const int32 Newest = (Next + HistorySize - 1) % HistorySize;
		if (Count == 0 || FVector2D::Distance(History[Newest], Position) >= HistorySpacing)
		{
			History[Next] = Position;
			Next = (Next + 1) % HistorySize;
			Count = FMath::Min(Count + 1, HistorySize);
		}
	}

	bool FCrackGuard::FindReturn(const FVector2D& Position, const FCrackWorld& World, FVector2D& OutReturn) const
	{
		const bool bKnown = IsFinitePoint(Position);
		const FVector2D From = bKnown ? Position : Latest;
		if (bHasLatest && IsValidReturn(Latest, From, World))
		{
			OutReturn = Latest;
			return true;
		}
		for (int32 Age = 1; Age <= Count; ++Age)
		{
			const FVector2D& Candidate = History[(Next + HistorySize - Age) % HistorySize];
			if (IsValidReturn(Candidate, From, World))
			{
				OutReturn = Candidate;
				return true;
			}
		}
		if (!bKnown)
		{
			return false;
		}
		// Nothing remembered serves: the closest edge of the cracks around that can be reached and stood on.
		double Best = TNumericLimits<double>::Max();
		const double Out = World.PlayerRadius + SafeMargin;
		for (const FBox2D& Crack : World.Cracks)
		{
			if (!IsUsableBox(Crack) || DistanceToBox(Position, Crack) >= World.PlayerRadius + SafeMargin)
			{
				continue;
			}
			const FVector2D Edges[] = {FVector2D(Crack.Min.X - Out, Position.Y), FVector2D(Crack.Max.X + Out, Position.Y),
				FVector2D(Position.X, Crack.Min.Y - Out), FVector2D(Position.X, Crack.Max.Y + Out)};
			for (const FVector2D& Edge : Edges)
			{
				const double Distance = FVector2D::Distance(Position, Edge);
				if (Distance < Best && IsValidReturn(Edge, Position, World))
				{
					Best = Distance;
					OutReturn = Edge;
				}
			}
		}
		return Best < TNumericLimits<double>::Max();
	}
} // namespace Ceniza
