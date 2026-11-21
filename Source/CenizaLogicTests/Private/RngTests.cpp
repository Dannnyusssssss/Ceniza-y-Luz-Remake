#include "CenizaLogicEvent.h"
#include "CenizaRng.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRngReferenceVectorTest, "CenizaYLuz.Logic.Rng.ReferenceVector", CENIZA_LOGIC_TEST_FLAGS)
bool FRngReferenceVectorTest::RunTest(const FString& Parameters)
{
	// Published PCG32 demo output for seed 42, stream 54.
	FRng Rng(42, 54);
	const uint32 Expected[] = {0xa15c02b7u, 0x7b47f409u, 0xba1d3330u, 0x83d2f293u, 0xbfa4784bu, 0xcbed606eu};
	for (const uint32 Value : Expected)
	{
		TestEqual(TEXT("PCG32 reference value"), Rng.NextUInt32(), Value);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRngReproducibleTest, "CenizaYLuz.Logic.Rng.Reproducible", CENIZA_LOGIC_TEST_FLAGS)
bool FRngReproducibleTest::RunTest(const FString& Parameters)
{
	FRng A(12345);
	FRng B(12345);
	FRng C(12346);
	bool bDifferent = false;
	for (int32 Index = 0; Index < 100; ++Index)
	{
		const uint32 Value = A.NextUInt32();
		TestEqual(TEXT("Same seed, same sequence"), B.NextUInt32(), Value);
		bDifferent |= C.NextUInt32() != Value;
	}
	TestTrue(TEXT("A different seed gives a different sequence"), bDifferent);

	// Reseeding replays the sequence from the start.
	FRng D(777);
	const uint32 First = D.NextUInt32();
	const uint32 Second = D.NextUInt32();
	D.Seed(777);
	TestEqual(TEXT("Reseed replays the first value"), D.NextUInt32(), First);
	TestEqual(TEXT("Reseed replays the second value"), D.NextUInt32(), Second);

	// Another stream with the same seed is another sequence.
	FRng E(777, 1);
	TestTrue(TEXT("Different stream, different sequence"), E.NextUInt32() != First || E.NextUInt32() != Second);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRngIntRangeTest, "CenizaYLuz.Logic.Rng.IntInRange", CENIZA_LOGIC_TEST_FLAGS)
bool FRngIntRangeTest::RunTest(const FString& Parameters)
{
	FRng Rng(2024);
	constexpr int32 Draws = 12000;
	int32 Counts[6] = {};
	for (int32 Index = 0; Index < Draws; ++Index)
	{
		const int32 Value = Rng.NextInt(1, 6);
		if (Value < 1 || Value > 6)
		{
			AddError(FString::Printf(TEXT("Value %d out of [1, 6]"), Value));
			return false;
		}
		++Counts[Value - 1];
	}
	for (int32 Face = 0; Face < 6; ++Face)
	{
		// Expected 2000 per face; a fair generator stays well inside this margin.
		TestTrue(*FString::Printf(TEXT("Face %d appears about a sixth of the time (%d)"), Face + 1, Counts[Face]),
			Counts[Face] > 1700 && Counts[Face] < 2300);
	}

	for (int32 Index = 0; Index < 1000; ++Index)
	{
		const int32 Value = Rng.NextInt(-5, -3);
		TestTrue(TEXT("Negative range"), Value >= -5 && Value <= -3);
	}
	TestEqual(TEXT("Min == Max"), Rng.NextInt(7, 7), 7);
	TestEqual(TEXT("Inverted range returns the minimum"), Rng.NextInt(9, 2), 9);

	// The whole int32 range must not overflow.
	for (int32 Index = 0; Index < 100; ++Index)
	{
		Rng.NextInt(MIN_int32, MAX_int32);
		const int32 Edge = Rng.NextInt(MAX_int32 - 1, MAX_int32);
		TestTrue(TEXT("Range at the top of int32"), Edge >= MAX_int32 - 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRngFloatRangeTest, "CenizaYLuz.Logic.Rng.FloatInUnitInterval", CENIZA_LOGIC_TEST_FLAGS)
bool FRngFloatRangeTest::RunTest(const FString& Parameters)
{
	FRng Rng(99);
	constexpr int32 Draws = 10000;
	double Sum = 0.0;
	for (int32 Index = 0; Index < Draws; ++Index)
	{
		const float Value = Rng.NextFloat();
		if (Value < 0.0f || Value >= 1.0f)
		{
			AddError(FString::Printf(TEXT("Float %f out of [0, 1)"), Value));
			return false;
		}
		Sum += Value;
	}
	const double Mean = Sum / Draws;
	TestTrue(*FString::Printf(TEXT("Mean is about 0.5 (%f)"), Mean), Mean > 0.47 && Mean < 0.53);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLogicEventDefaultsTest, "CenizaYLuz.Logic.Event.Defaults", CENIZA_LOGIC_TEST_FLAGS)
bool FLogicEventDefaultsTest::RunTest(const FString& Parameters)
{
	const FLogicEvent Event;
	TestEqual(TEXT("Default type is None"), Event.Type, ELogicEventType::None);
	TestEqual(TEXT("No source"), Event.SourceId, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("No target"), Event.TargetId, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("Step zero"), Event.Step, static_cast<int64>(0));
	// Values data may refer to: they must never be renumbered.
	TestEqual(TEXT("None is 0"), static_cast<int32>(ELogicEventType::None), 0);
	TestEqual(TEXT("ComboStepStarted is 1"), static_cast<int32>(ELogicEventType::ComboStepStarted), 1);
	TestEqual(TEXT("FlashRequested is 8"), static_cast<int32>(ELogicEventType::FlashRequested), 8);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
