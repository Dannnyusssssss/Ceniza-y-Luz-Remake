#include "CenizaFixedStep.h"
#include "CenizaHitStop.h"
#include "CenizaTestFlags.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	FHitStopParams StopParams()
	{
		FHitStopParams P;
		P.Duration = 0.05;
		P.MaxDuration = 0.12;
		return P;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHitStopBasicTest, "CenizaYLuz.Logic.HitStop.FreezesForTheDuration", CENIZA_LOGIC_TEST_FLAGS)
bool FHitStopBasicTest::RunTest(const FString& Parameters)
{
	FHitStop Stop;
	TestFalse(TEXT("Not frozen at first"), Stop.IsActive());
	Stop.RequestHit(StopParams(), false, 10);
	TestTrue(TEXT("A blow freezes"), Stop.IsActive());
	TestEqual(TEXT("For 0.05 s"), Stop.GetRemaining(), 0.05, 1e-9);
	Stop.Advance(0.03);
	TestTrue(TEXT("Still frozen after 0.03 s"), Stop.IsActive());
	Stop.Advance(0.03);
	TestFalse(TEXT("Free after 0.06 s"), Stop.IsActive());
	TestEqual(TEXT("Nothing left over"), Stop.GetRemaining(), 0.0);
	Stop.Advance(1.0);
	TestFalse(TEXT("Time alone does not freeze"), Stop.IsActive());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHitStopStackTest, "CenizaYLuz.Logic.HitStop.NoStackingInOneStepAndCap", CENIZA_LOGIC_TEST_FLAGS)
bool FHitStopStackTest::RunTest(const FString& Parameters)
{
	// Several blows in the same logic step (a swing that hits three enemies) count once.
	FHitStop Same;
	Same.RequestHit(StopParams(), false, 20);
	Same.RequestHit(StopParams(), false, 20);
	Same.RequestHit(StopParams(), false, 20);
	TestEqual(TEXT("Three blows in one step freeze as one"), Same.GetRemaining(), 0.05, 1e-9);

	// Blows in different steps add up, up to the cap.
	FHitStop Chain;
	Chain.RequestHit(StopParams(), false, 1);
	Chain.RequestHit(StopParams(), false, 2);
	TestEqual(TEXT("Two blows in two steps: 0.1 s"), Chain.GetRemaining(), 0.10, 1e-9);
	Chain.RequestHit(StopParams(), false, 3);
	TestEqual(TEXT("A third is capped at MaxDuration (0.12)"), Chain.GetRemaining(), 0.12, 1e-9);
	for (int32 Step = 4; Step < 40; ++Step)
	{
		Chain.RequestHit(StopParams(), false, Step);
	}
	TestEqual(TEXT("It never grows past the cap"), Chain.GetRemaining(), 0.12, 1e-9);

	// Whatever the data says, never above the absolute limit.
	FHitStopParams Huge;
	Huge.Duration = 5.0;
	Huge.MaxDuration = 10.0;
	FHitStop Capped;
	Capped.RequestHit(Huge, false, 1);
	TestEqual(TEXT("Absolute limit"), Capped.GetRemaining(), HitStopAbsoluteMax, 1e-9);
	TestTrue(TEXT("Which is short"), HitStopAbsoluteMax <= 0.2 + 1e-12);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHitStopReduceMotionTest, "CenizaYLuz.Logic.HitStop.ReduceMotionDisables", CENIZA_LOGIC_TEST_FLAGS)
bool FHitStopReduceMotionTest::RunTest(const FString& Parameters)
{
	FHitStop Reduced;
	Reduced.RequestHit(StopParams(), true, 1);
	TestFalse(TEXT("Reduce motion: no freeze at all"), Reduced.IsActive());
	TestEqual(TEXT("Nothing pending"), Reduced.GetRemaining(), 0.0);

	// Turning it on in the middle of a freeze ends it at once.
	FHitStop Running;
	Running.RequestHit(StopParams(), false, 1);
	TestTrue(TEXT("Frozen"), Running.IsActive());
	Running.Cancel();
	TestFalse(TEXT("Cancelled"), Running.IsActive());

	// A cancelled step can still be requested again (the step counter is not poisoned).
	Running.RequestHit(StopParams(), false, 2);
	TestTrue(TEXT("Works again afterwards"), Running.IsActive());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHitStopInvalidTest, "CenizaYLuz.Logic.HitStop.InvalidInput", CENIZA_LOGIC_TEST_FLAGS)
bool FHitStopInvalidTest::RunTest(const FString& Parameters)
{
	FHitStop Stop;
	FHitStopParams Zero;
	Zero.Duration = 0.0;
	Stop.RequestHit(Zero, false, 1);
	TestFalse(TEXT("Zero duration: no freeze"), Stop.IsActive());
	FHitStopParams Negative;
	Negative.Duration = -0.1;
	Stop.RequestHit(Negative, false, 2);
	TestFalse(TEXT("Negative: no freeze"), Stop.IsActive());
	FHitStopParams NotANumber;
	NotANumber.Duration = std::numeric_limits<double>::quiet_NaN();
	Stop.RequestHit(NotANumber, false, 3);
	TestFalse(TEXT("Not a number: no freeze"), Stop.IsActive());
	FHitStopParams NoCap = StopParams();
	NoCap.MaxDuration = 0.0;
	Stop.RequestHit(NoCap, false, 4);
	TestFalse(TEXT("A cap of zero allows nothing"), Stop.IsActive());

	Stop.RequestHit(StopParams(), false, 5);
	Stop.Advance(std::numeric_limits<double>::quiet_NaN());
	Stop.Advance(-1.0);
	TestEqual(TEXT("A bad delta changes nothing"), Stop.GetRemaining(), 0.05, 1e-9);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
