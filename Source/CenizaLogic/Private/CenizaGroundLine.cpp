#include "CenizaGroundLine.h"

namespace Ceniza
{
	double FollowGround(const FVector2D& At, double FromGroundZ, double Distance, FFindGround FindGround)
	{
		const double Highest = FromGroundZ + FMath::Max(Distance, 0.0) * GroundLineRiseShare + GroundLineRiseSlack;
		double Found = FromGroundZ;
		return FindGround(At, Highest, FromGroundZ - GroundLineMaxDrop, Found) ? Found : FromGroundZ;
	}

	bool IsWallAlongGround(const FVector& FromFeet, const FVector2D& To, double Lift, FFindGround FindGround, FIsSegmentBlocked IsBlocked)
	{
		const FVector2D From(FromFeet.X, FromFeet.Y);
		const double Length = FVector2D::Distance(From, To);
		if (!FMath::IsFinite(Length))
		{
			return false;
		}
		// The body floats a little above its floor: that gap is kept too, so flat ground gives a level line.
		double Ground = FollowGround(From, FromFeet.Z, 0.0, FindGround);
		const double Height = FromFeet.Z + Lift - Ground;
		const int32 Steps = FMath::Clamp(FMath::CeilToInt32(Length / GroundLineStep), 1, GroundLineMaxSteps);
		const double Piece = Length / Steps;
		FVector Start(From.X, From.Y, Ground + Height);
		for (int32 Index = 1; Index <= Steps; ++Index)
		{
			const FVector2D At = FMath::Lerp(From, To, static_cast<double>(Index) / Steps);
			Ground = FollowGround(At, Ground, Piece, FindGround);
			const FVector End(At.X, At.Y, Ground + Height);
			if (IsBlocked(Start, End))
			{
				return true;
			}
			Start = End;
		}
		return false;
	}
} // namespace Ceniza
