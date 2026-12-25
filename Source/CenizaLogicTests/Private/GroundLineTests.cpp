#include "CenizaGroundLine.h"
#include "CenizaTestFlags.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** A wall across the X axis: from MinX to MaxX, Height above the ground it stands on. */
	struct FGroundLineWall
	{
		double MinX = 0.0;
		double MaxX = 0.0;
		double Height = 0.0;
	};

	/** A flat slice of the world along X: a terrain (ripples and one smooth hill) and walls standing on it. */
	struct FGroundLineWorld
	{
		double Ripple = 0.0;
		double RippleLength = 1800.0;
		double HillX = 0.0;
		double HillHeight = 0.0;
		double HillRadius = 1000.0;
		TArray<FGroundLineWall> Walls;
		/** The segments the line was cut into, in order. */
		TArray<TPair<FVector, FVector>> Asked;

		double Terrain(double X) const
		{
			double Z = Ripple * FMath::Sin(2.0 * UE_DOUBLE_PI * X / RippleLength);
			const double Away = FMath::Abs(X - HillX);
			if (Away < HillRadius)
			{
				Z += HillHeight * FMath::Square(FMath::Cos(0.5 * UE_DOUBLE_PI * Away / HillRadius));
			}
			return Z;
		}

		bool FindGround(const FVector2D& At, double HighestZ, double LowestZ, double& OutZ) const
		{
			bool bFound = false;
			const auto Offer = [&](double Z)
			{
				if (Z <= HighestZ && Z >= LowestZ && (!bFound || Z > OutZ))
				{
					OutZ = Z;
					bFound = true;
				}
			};
			Offer(Terrain(At.X));
			for (const FGroundLineWall& Wall : Walls)
			{
				if (At.X >= Wall.MinX && At.X <= Wall.MaxX)
				{
					Offer(Terrain(At.X) + Wall.Height);
				}
			}
			return bFound;
		}

		/** A probe of this radius along the segment: the ground stops it as much as a wall does. */
		bool Blocked(const FVector& From, const FVector& To, double Radius) const
		{
			constexpr int32 Samples = 200;
			for (int32 Index = 0; Index <= Samples; ++Index)
			{
				const FVector P = FMath::Lerp(From, To, static_cast<double>(Index) / Samples);
				if (P.Z - Radius < Terrain(P.X))
				{
					return true;
				}
				for (const FGroundLineWall& Wall : Walls)
				{
					if (P.X + Radius > Wall.MinX && P.X - Radius < Wall.MaxX && P.Z - Radius < Terrain(P.X) + Wall.Height)
					{
						return true;
					}
				}
			}
			return false;
		}
	};

	constexpr double GroundLineRadius = 36.0;
	constexpr double GroundLineLift = 50.0;
	/** The body floats this much over its floor, as the character movement does. */
	constexpr double GroundLineFloat = 2.0;

	bool GroundLineWall(FGroundLineWorld& World, double FromX, double ToX)
	{
		World.Asked.Reset();
		const FVector Feet(FromX, 0.0, World.Terrain(FromX) + GroundLineFloat);
		return Ceniza::IsWallAlongGround(
			Feet, FVector2D(ToX, 0.0), GroundLineLift, [&World](const FVector2D& At, double Highest, double Lowest, double& OutZ)
			{ return World.FindGround(At, Highest, Lowest, OutZ); },
			[&World](const FVector& Start, const FVector& End)
			{
				World.Asked.Emplace(Start, End);
				return World.Blocked(Start, End, GroundLineRadius);
			});
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGroundLineFlatTest, "CenizaYLuz.Logic.GroundLine.FlatIsTheStraightLine", CENIZA_LOGIC_TEST_FLAGS)
bool FGroundLineFlatTest::RunTest(const FString& Parameters)
{
	FGroundLineWorld World;
	TestFalse(TEXT("Nothing in the way on flat ground"), GroundLineWall(World, -300.0, 650.0));
	TestEqual(TEXT("Cut in pieces no longer than the step"), World.Asked.Num(), 10);
	FVector Last(-300.0, 0.0, GroundLineFloat + GroundLineLift);
	for (const TPair<FVector, FVector>& Piece : World.Asked)
	{
		TestTrue(TEXT("Each piece starts where the one before ended"), Piece.Key.Equals(Last, 1e-6));
		TestEqual(TEXT("Level, at the height of the straight line"), Piece.Value.Z, GroundLineFloat + GroundLineLift, 1e-6);
		Last = Piece.Value;
	}
	TestEqual(TEXT("It ends at the target"), Last.X, 650.0, 1e-6);

	World.Walls.Add({100.0, 160.0, 110.0});
	TestTrue(TEXT("A wall between the two"), GroundLineWall(World, -300.0, 650.0));
	TestTrue(TEXT("And seen from the other side"), GroundLineWall(World, 650.0, -300.0));
	TestFalse(TEXT("A wall beyond the target does not count"), GroundLineWall(World, -700.0, 0.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGroundLineTerrainTest, "CenizaYLuz.Logic.GroundLine.TerrainIsNotAWall", CENIZA_LOGIC_TEST_FLAGS)
bool FGroundLineTerrainTest::RunTest(const FString& Parameters)
{
	// Ripples of 25 cm and at most 5 degrees, with and without a hill of 120 cm.
	for (const double Hill : {0.0, 120.0})
	{
		FGroundLineWorld World;
		World.Ripple = 25.0;
		World.HillHeight = Hill;
		TestFalse(TEXT("Across the whole terrain"), GroundLineWall(World, -1200.0, 1200.0));
		TestFalse(TEXT("And back"), GroundLineWall(World, 1200.0, -1200.0));
		TestFalse(TEXT("Uphill"), GroundLineWall(World, -1200.0, 0.0));
		TestFalse(TEXT("Downhill"), GroundLineWall(World, 0.0, 1350.0));
		for (double From = -900.0; From <= 900.0; From += 130.0)
		{
			TestFalse(TEXT("From anywhere to anywhere"), GroundLineWall(World, From, From + 700.0));
		}
		// The old horizontal line at the height of the enemy does touch this terrain.
		const double Height = World.Terrain(-450.0) + GroundLineFloat + GroundLineLift;
		TestTrue(TEXT("A straight line would have said wall"),
			World.Blocked(FVector(-450.0, 0.0, Height), FVector(450.0, 0.0, Height), GroundLineRadius));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGroundLineWallsTest, "CenizaYLuz.Logic.GroundLine.WallsOnTerrain", CENIZA_LOGIC_TEST_FLAGS)
bool FGroundLineWallsTest::RunTest(const FString& Parameters)
{
	// A wall behind the hill, on its crest, and on each of its slopes: always met, from both sides.
	for (const double WallX : {-500.0, -30.0, 500.0, 1100.0})
	{
		FGroundLineWorld World;
		World.Ripple = 25.0;
		World.HillHeight = 120.0;
		World.Walls.Add({WallX, WallX + 60.0, 110.0});
		TestTrue(TEXT("The wall counts from the left"), GroundLineWall(World, -1300.0, 1300.0));
		TestTrue(TEXT("And from the right"), GroundLineWall(World, 1300.0, -1300.0));
	}
	// A thin post between two looks at the ground, and a wall right in front of the enemy.
	FGroundLineWorld World;
	World.Walls.Add({240.0, 260.0, 110.0});
	TestTrue(TEXT("A thin wall between samples"), GroundLineWall(World, 0.0, 600.0));
	TestTrue(TEXT("A wall touching the enemy"), GroundLineWall(World, 225.0, 600.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGroundLineEdgesTest, "CenizaYLuz.Logic.GroundLine.MissingGroundAndBadInput", CENIZA_LOGIC_TEST_FLAGS)
bool FGroundLineEdgesTest::RunTest(const FString& Parameters)
{
	int32 Pieces = 0;
	const auto NoGround = [](const FVector2D&, double, double, double&) { return false; };
	const auto Count = [this, &Pieces](const FVector&, const FVector& End)
	{
		TestEqual(TEXT("Without ground the line keeps its height"), End.Z, 12.0 + GroundLineLift, 1e-6);
		++Pieces;
		return false;
	};
	TestFalse(TEXT("A hole is not a wall"),
		Ceniza::IsWallAlongGround(FVector(0.0, 0.0, 12.0), FVector2D(250.0, 0.0), GroundLineLift, NoGround, Count));
	TestEqual(TEXT("All the pieces were looked at"), Pieces, 3);

	Pieces = 0;
	TestFalse(TEXT("A very long line has a bounded number of pieces"),
		Ceniza::IsWallAlongGround(FVector(0.0, 0.0, 12.0), FVector2D(1.0e7, 0.0), GroundLineLift, NoGround, Count));
	TestEqual(TEXT("At most the limit"), Pieces, Ceniza::GroundLineMaxSteps);

	Pieces = 0;
	TestFalse(TEXT("A target that is not a number"),
		Ceniza::IsWallAlongGround(
			FVector(0.0, 0.0, 12.0), FVector2D(std::numeric_limits<double>::quiet_NaN(), 0.0), GroundLineLift, NoGround, Count));
	TestEqual(TEXT("Nothing is asked of the world"), Pieces, 0);
	TestEqual(TEXT("FollowGround keeps the height when there is none"), Ceniza::FollowGround(FVector2D::ZeroVector, 7.0, 50.0, NoGround),
		7.0, 1e-9);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
