#include "CenizaGeometry.h"

namespace Ceniza
{
	namespace
	{
		/** Widens Span with the slab test of an axis aligned box. */
		void AddBoxSpan(
			const FVector2D& Origin, const FVector2D& Direction, const FVector2D& Min, const FVector2D& Max, FRaySpan& Span, bool& bHit)
		{
			double Enter = -TNumericLimits<double>::Max();
			double Exit = TNumericLimits<double>::Max();
			for (int32 Axis = 0; Axis < 2; ++Axis)
			{
				if (FMath::Abs(Direction[Axis]) < UE_DOUBLE_SMALL_NUMBER)
				{
					if (Origin[Axis] <= Min[Axis] || Origin[Axis] >= Max[Axis])
					{
						return;
					}
					continue;
				}
				double Near = (Min[Axis] - Origin[Axis]) / Direction[Axis];
				double Far = (Max[Axis] - Origin[Axis]) / Direction[Axis];
				if (Near > Far)
				{
					Swap(Near, Far);
				}
				Enter = FMath::Max(Enter, Near);
				Exit = FMath::Min(Exit, Far);
			}
			if (Enter >= Exit)
			{
				return;
			}
			Span.Enter = bHit ? FMath::Min(Span.Enter, Enter) : Enter;
			Span.Exit = bHit ? FMath::Max(Span.Exit, Exit) : Exit;
			bHit = true;
		}
	} // namespace

	bool IsFinitePoint(const FVector2D& Point)
	{
		return FMath::IsFinite(Point.X) && FMath::IsFinite(Point.Y);
	}

	bool IsUsableBox(const FBox2D& Box)
	{
		return Box.bIsValid && IsFinitePoint(Box.Min) && IsFinitePoint(Box.Max) && Box.Min.X <= Box.Max.X && Box.Min.Y <= Box.Max.Y;
	}

	FBox2D MakeBox(const FVector2D& Centre, double HalfX, double HalfY)
	{
		if (!IsFinitePoint(Centre) || !(HalfX >= 0.0) || !(HalfY >= 0.0) || !FMath::IsFinite(HalfX) || !FMath::IsFinite(HalfY))
		{
			return FBox2D(ForceInit);
		}
		const FVector2D Half(HalfX, HalfY);
		return FBox2D(Centre - Half, Centre + Half);
	}

	double DistanceToBox(const FVector2D& Point, const FBox2D& Box)
	{
		const double X = FMath::Max3(Box.Min.X - Point.X, 0.0, Point.X - Box.Max.X);
		const double Y = FMath::Max3(Box.Min.Y - Point.Y, 0.0, Point.Y - Box.Max.Y);
		return FMath::Sqrt(X * X + Y * Y);
	}

	FVector2D AwayFromBox(const FVector2D& Point, const FBox2D& Box)
	{
		const FVector2D Closest(FMath::Clamp(Point.X, Box.Min.X, Box.Max.X), FMath::Clamp(Point.Y, Box.Min.Y, Box.Max.Y));
		return (Point - Closest).GetSafeNormal();
	}

	bool CircleOverlapsBox(const FVector2D& Centre, double Radius, const FBox2D& Box)
	{
		return IsUsableBox(Box) && DistanceToBox(Centre, Box) < Radius;
	}

	FVector2D KeepCircleOut(const FVector2D& Centre, double Radius, const FVector2D& Velocity, double Dt, const FBox2D& Box)
	{
		if (!IsUsableBox(Box) || !(Dt > 0.0))
		{
			return Velocity;
		}
		// The box grown by the circle (square corners: a little stricter than the exact shape, and never less).
		const FBox2D Grown = Box.ExpandBy(FMath::Max(Radius, 0.0));
		const auto IsIn = [&Grown](const FVector2D& Point) { return Grown.IsInside(Point); };
		FVector2D Out = Velocity;
		if (IsIn(Centre))
		{
			const double Sides[4] = {Centre.X - Grown.Min.X, Grown.Max.X - Centre.X, Centre.Y - Grown.Min.Y, Grown.Max.Y - Centre.Y};
			int32 Nearest = 0;
			for (int32 Side = 1; Side < 4; ++Side)
			{
				Nearest = Sides[Side] < Sides[Nearest] ? Side : Nearest;
			}
			double& Across = Nearest < 2 ? Out.X : Out.Y;
			Across = Nearest % 2 == 0 ? FMath::Min(Across, 0.0) : FMath::Max(Across, 0.0);
			return Out;
		}
		if (!IsIn(Centre + Out * Dt))
		{
			return Out;
		}
		const FVector2D AlongY(0.0, Out.Y);
		const FVector2D AlongX(Out.X, 0.0);
		if (!IsIn(Centre + AlongY * Dt))
		{
			return AlongY;
		}
		return IsIn(Centre + AlongX * Dt) ? FVector2D::ZeroVector : AlongX;
	}

	bool CircleOverlapsAny(const FVector2D& Centre, double Radius, TConstArrayView<FBox2D> Boxes)
	{
		for (const FBox2D& Box : Boxes)
		{
			if (CircleOverlapsBox(Centre, Radius, Box))
			{
				return true;
			}
		}
		return false;
	}

	bool RaySpanBox(const FVector2D& Origin, const FVector2D& Direction, const FBox2D& Box, double Radius, FRaySpan& OutSpan)
	{
		if (!IsUsableBox(Box))
		{
			return false;
		}
		// A box grown by a circle: two wider boxes and a circle on each corner. The whole is convex, so one span covers it.
		const double R = FMath::Max(Radius, 0.0);
		bool bHit = false;
		AddBoxSpan(Origin, Direction, Box.Min - FVector2D(R, 0.0), Box.Max + FVector2D(R, 0.0), OutSpan, bHit);
		AddBoxSpan(Origin, Direction, Box.Min - FVector2D(0.0, R), Box.Max + FVector2D(0.0, R), OutSpan, bHit);
		if (R > 0.0)
		{
			const FVector2D Corners[] = {Box.Min, Box.Max, FVector2D(Box.Min.X, Box.Max.Y), FVector2D(Box.Max.X, Box.Min.Y)};
			for (const FVector2D& Corner : Corners)
			{
				FRaySpan Round;
				if (RaySpanCircle(Origin, Direction, Corner, R, Round))
				{
					OutSpan.Enter = bHit ? FMath::Min(OutSpan.Enter, Round.Enter) : Round.Enter;
					OutSpan.Exit = bHit ? FMath::Max(OutSpan.Exit, Round.Exit) : Round.Exit;
					bHit = true;
				}
			}
		}
		return bHit;
	}

	bool RaySpanCircle(const FVector2D& Origin, const FVector2D& Direction, const FVector2D& Centre, double Radius, FRaySpan& OutSpan)
	{
		if (!IsFinitePoint(Centre) || !(Radius > 0.0) || !FMath::IsFinite(Radius))
		{
			return false;
		}
		const FVector2D ToCentre = Centre - Origin;
		const double Along = FVector2D::DotProduct(ToCentre, Direction);
		const double Discriminant = Along * Along - ToCentre.SizeSquared() + Radius * Radius;
		if (!(Discriminant > 0.0))
		{
			return false;
		}
		const double Half = FMath::Sqrt(Discriminant);
		OutSpan.Enter = Along - Half;
		OutSpan.Exit = Along + Half;
		return true;
	}

	bool IsLineBlocked(const FVector2D& From, const FVector2D& To, TConstArrayView<FBox2D> Boxes, double Radius)
	{
		const FVector2D Delta = To - From;
		const double Length = Delta.Size();
		if (!(Length > UE_DOUBLE_SMALL_NUMBER))
		{
			return CircleOverlapsAny(From, Radius, Boxes);
		}
		const FVector2D Direction = Delta / Length;
		for (const FBox2D& Box : Boxes)
		{
			FRaySpan Span;
			if (RaySpanBox(From, Direction, Box, Radius, Span) && Span.Exit > 0.0 && Span.Enter < Length)
			{
				return true;
			}
		}
		return false;
	}

	double DistanceToSegment(const FVector2D& Point, const FVector2D& A, const FVector2D& B)
	{
		const FVector2D Segment = B - A;
		const double LengthSquared = Segment.SizeSquared();
		const double T = LengthSquared > 0.0 ? FMath::Clamp(FVector2D::DotProduct(Point - A, Segment) / LengthSquared, 0.0, 1.0) : 0.0;
		return FVector2D::Distance(Point, A + Segment * T);
	}
} // namespace Ceniza
