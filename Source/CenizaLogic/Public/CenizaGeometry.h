#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/*
	 * Flat shapes of a zone on the ground plane (cm) for the rules that move things without the engine: walls, shut gates and
	 * cracks are boxes, pillars are circles. All queries are exact (no sampling), so a thin wall is never jumped over, however
	 * large the step. A shape that is not valid or not finite is ignored.
	 */

	/** A round obstacle (a column, a tree). */
	struct FSolidCircle
	{
		FVector2D Centre = FVector2D::ZeroVector;
		double Radius = 0.0;
	};

	/** Where a moving circle overlaps a shape, in distance along its ray. Either end may be negative (behind the start). */
	struct FRaySpan
	{
		double Enter = 0.0;
		double Exit = 0.0;
	};

	CENIZALOGIC_API bool IsFinitePoint(const FVector2D& Point);

	/** A valid, finite box with Min <= Max. */
	CENIZALOGIC_API bool IsUsableBox(const FBox2D& Box);

	/** A box from its centre and half sizes (not valid if a number is not finite or a half size is negative). */
	CENIZALOGIC_API FBox2D MakeBox(const FVector2D& Centre, double HalfX, double HalfY);

	/** Distance from a point to a box (0 inside). */
	CENIZALOGIC_API double DistanceToBox(const FVector2D& Point, const FBox2D& Box);

	/** Unit vector from the closest point of the box to Point; zero inside the box. */
	CENIZALOGIC_API FVector2D AwayFromBox(const FVector2D& Point, const FBox2D& Box);

	/** True if a circle of Radius at Centre overlaps the box (touching the edge does not count). */
	CENIZALOGIC_API bool CircleOverlapsBox(const FVector2D& Centre, double Radius, const FBox2D& Box);

	/**
	 * The part of Velocity that does not take a circle into the box in Dt seconds: it slides along the side it would cross. One that
	 * already overlaps it may only move outwards or along the nearest side. A box that is not usable changes nothing.
	 */
	CENIZALOGIC_API FVector2D KeepCircleOut(
		const FVector2D& Centre, double Radius, const FVector2D& Velocity, double Dt, const FBox2D& Box);

	CENIZALOGIC_API bool CircleOverlapsAny(const FVector2D& Centre, double Radius, TConstArrayView<FBox2D> Boxes);

	/** Span of the ray (unit Direction) along which a circle of Radius overlaps the box. False if it never does. */
	CENIZALOGIC_API bool RaySpanBox(
		const FVector2D& Origin, const FVector2D& Direction, const FBox2D& Box, double Radius, FRaySpan& OutSpan);

	/** Span of the ray (unit Direction) inside a circle. False if it misses it. */
	CENIZALOGIC_API bool RaySpanCircle(
		const FVector2D& Origin, const FVector2D& Direction, const FVector2D& Centre, double Radius, FRaySpan& OutSpan);

	/** True if the straight line from From to To, as wide as Radius, is stopped by one of the boxes. */
	CENIZALOGIC_API bool IsLineBlocked(const FVector2D& From, const FVector2D& To, TConstArrayView<FBox2D> Boxes, double Radius = 0.0);

	/** Distance from a point to the segment A-B. */
	CENIZALOGIC_API double DistanceToSegment(const FVector2D& Point, const FVector2D& A, const FVector2D& B);
} // namespace Ceniza
