#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

/*
 * Lines that follow the ground. The floor of the zones is not flat (ripples and gentle hills), so "is there a wall between these two"
 * cannot be asked with one straight horizontal line: a rise of the terrain would answer yes. The line is cut in short pieces, each
 * end as high above the ground under it as the line starts, and only what stands on the ground is met. The world itself (where the
 * ground is, what a piece touches) is asked through the functions the game layer passes in.
 */
namespace Ceniza
{
	/** Longest piece (cm) of the line between two looks at the ground. */
	inline constexpr double GroundLineStep = 100.0;
	/**
	 * What counts as the ground going on, and not as something standing on it: a rise of this share of the distance walked plus a
	 * little slack (cm). It is above the steepest terrain of the zones (hills and ripples together) and below the obstacles.
	 */
	inline constexpr double GroundLineRiseShare = 0.3;
	inline constexpr double GroundLineRiseSlack = 5.0;
	/** How far below the last ground height the next one is looked for (cm). */
	inline constexpr double GroundLineMaxDrop = 400.0;
	/** Most pieces of one line: a longer one has longer pieces. */
	inline constexpr int32 GroundLineMaxSteps = 64;

	/** The walkable surface under At, the highest one between HighestZ and LowestZ: true, and its height in OutZ. */
	using FFindGround = TFunctionRef<bool(const FVector2D& At, double HighestZ, double LowestZ, double& OutZ)>;

	/** True if a body moving along the segment From-To touches something solid. */
	using FIsSegmentBlocked = TFunctionRef<bool(const FVector& From, const FVector& To)>;

	/** Height of the ground at At, Distance further than a point whose ground was FromGroundZ (which is kept if none is found). */
	CENIZALOGIC_API double FollowGround(const FVector2D& At, double FromGroundZ, double Distance, FFindGround FindGround);

	/**
	 * True if something solid stands between the two points on the ground plane. The line starts Lift above FromFeet and keeps that
	 * height over the ground all the way to To; on flat ground it is the straight horizontal line.
	 */
	CENIZALOGIC_API bool IsWallAlongGround(
		const FVector& FromFeet, const FVector2D& To, double Lift, FFindGround FindGround, FIsSegmentBlocked IsBlocked);
} // namespace Ceniza
