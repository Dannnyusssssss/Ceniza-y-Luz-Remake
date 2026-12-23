#include "CenizaRng.h"
#include "CenizaSparks.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	constexpr double SparkTestStep = 1.0 / 60.0;

	FSparkParams SparkTestParams()
	{
		return {260.0, 900.0, 60.0, 0.35, 25.0, 250.0};
	}

	int32 RunSparks(FSparkField& Field, double Seconds, const FVector2D& Player, bool bCanCollect = true)
	{
		int32 Collected = 0;
		for (double Time = 0.0; Time < Seconds; Time += SparkTestStep)
		{
			Collected += Field.Advance(SparkTestStep, Player, bCanCollect, SparkTestParams());
		}
		return Collected;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSparkBurstTest, "CenizaYLuz.Logic.Sparks.BurstSpreadsAndSettles", CENIZA_LOGIC_TEST_FLAGS)
bool FSparkBurstTest::RunTest(const FString& Parameters)
{
	FSparkField Field;
	Field.Reset();
	FRng Rng(7);
	Field.Burst(FVector2D::ZeroVector, 3, SparkTestParams(), Rng);
	TestEqual(TEXT("Three sparks"), Field.GetSparks().Num(), 3);
	TestEqual(TEXT("Far away nothing is picked up"), RunSparks(Field, 2.0, FVector2D(5000.0, 0.0)), 0);
	for (const FSpark& Spark : Field.GetSparks())
	{
		TestTrue(TEXT("Moved out"), Spark.Position.Size() > 10.0);
		TestTrue(TEXT("Stays near"), Spark.Position.Size() < 250.0);
		TestTrue(TEXT("Braked"), Spark.Velocity.Size() < 5.0);
	}

	FSparkField Again;
	Again.Reset();
	FRng Same(7);
	Again.Burst(FVector2D::ZeroVector, 3, SparkTestParams(), Same);
	RunSparks(Again, 2.0, FVector2D(5000.0, 0.0));
	TestTrue(TEXT("Same seed, same place"), Again.GetSparks()[2].Position.Equals(Field.GetSparks()[2].Position, 1.0e-6));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSparkPickupTest, "CenizaYLuz.Logic.Sparks.MagnetAndPickup", CENIZA_LOGIC_TEST_FLAGS)
bool FSparkPickupTest::RunTest(const FString& Parameters)
{
	FSparkField Field;
	Field.Reset();
	FRng Rng(11);
	Field.Burst(FVector2D::ZeroVector, 5, SparkTestParams(), Rng);
	TestEqual(TEXT("Nothing before it settles"), RunSparks(Field, 0.2, FVector2D::ZeroVector), 0);
	TestEqual(TEXT("Nothing for a fallen player"), RunSparks(Field, 1.0, FVector2D(100.0, 0.0), false), 0);
	TestEqual(TEXT("All of them fly in"), RunSparks(Field, 2.0, FVector2D(100.0, 0.0)), 5);
	TestEqual(TEXT("None left"), Field.GetSparks().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSparkLimitTest, "CenizaYLuz.Logic.Sparks.LifetimeAndCapacity", CENIZA_LOGIC_TEST_FLAGS)
bool FSparkLimitTest::RunTest(const FString& Parameters)
{
	FSparkField Field;
	Field.Reset();
	FRng Rng(3);
	Field.Burst(FVector2D::ZeroVector, FSparkField::MaxSparks + 20, SparkTestParams(), Rng);
	TestEqual(TEXT("Capped"), Field.GetSparks().Num(), FSparkField::MaxSparks);
	int32 Value = 0;
	for (const FSpark& Spark : Field.GetSparks())
	{
		Value += Spark.Value;
	}
	TestEqual(TEXT("No value lost"), Value, FSparkField::MaxSparks + 20);
	RunSparks(Field, 26.0, FVector2D(5000.0, 0.0));
	TestEqual(TEXT("Gone after their lifetime"), Field.GetSparks().Num(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
