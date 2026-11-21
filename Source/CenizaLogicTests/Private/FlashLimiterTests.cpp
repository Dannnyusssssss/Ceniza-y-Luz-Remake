#include "CenizaFlashLimiter.h"
#include "CenizaRng.h"
#include "CenizaTestFlags.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

// Times in these tests are multiples of 0.125, which a double represents exactly, so the window edges are exact.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlashLimiterThreePerSecondTest, "CenizaYLuz.Logic.Flash.ThreePerSecond", CENIZA_LOGIC_TEST_FLAGS)
bool FFlashLimiterThreePerSecondTest::RunTest(const FString& Parameters)
{
	FFlashLimiter Limiter;
	TestTrue(TEXT("1st flash"), Limiter.TryAuthorize(0.0));
	TestTrue(TEXT("2nd flash"), Limiter.TryAuthorize(0.25));
	TestTrue(TEXT("3rd flash"), Limiter.TryAuthorize(0.5));
	TestFalse(TEXT("4th flash inside the second is blocked"), Limiter.TryAuthorize(0.75));
	TestFalse(TEXT("Still blocked just before the window ends"), Limiter.TryAuthorize(0.875));
	TestTrue(TEXT("Allowed again when the first one leaves the window"), Limiter.TryAuthorize(1.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlashLimiterSlidingWindowTest, "CenizaYLuz.Logic.Flash.SlidingWindow", CENIZA_LOGIC_TEST_FLAGS)
bool FFlashLimiterSlidingWindowTest::RunTest(const FString& Parameters)
{
	FFlashLimiter Limiter;
	TestTrue(TEXT("t=0"), Limiter.TryAuthorize(0.0));
	TestTrue(TEXT("t=0.25"), Limiter.TryAuthorize(0.25));
	TestTrue(TEXT("t=0.5"), Limiter.TryAuthorize(0.5));
	TestTrue(TEXT("t=1.0 (first expired)"), Limiter.TryAuthorize(1.0));
	// Window now holds 0.25, 0.5, 1.0.
	TestFalse(TEXT("t=1.125 blocked: 0.25 is still inside"), Limiter.TryAuthorize(1.125));
	TestTrue(TEXT("t=1.25: 0.25 has left"), Limiter.TryAuthorize(1.25));
	// Window now holds 0.5, 1.0, 1.25.
	TestFalse(TEXT("t=1.375 blocked"), Limiter.TryAuthorize(1.375));
	TestTrue(TEXT("t=1.5: 0.5 has left"), Limiter.TryAuthorize(1.5));
	// Long pause: everything expires.
	TestTrue(TEXT("After a pause, a flash"), Limiter.TryAuthorize(10.0));
	TestTrue(TEXT("After a pause, a second"), Limiter.TryAuthorize(10.0));
	TestTrue(TEXT("After a pause, a third (same instant)"), Limiter.TryAuthorize(10.0));
	TestFalse(TEXT("After a pause, a fourth is blocked"), Limiter.TryAuthorize(10.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFlashLimiterRefusalsFreeTest, "CenizaYLuz.Logic.Flash.RefusalsDoNotConsumeBudget", CENIZA_LOGIC_TEST_FLAGS)
bool FFlashLimiterRefusalsFreeTest::RunTest(const FString& Parameters)
{
	FFlashLimiter Limiter;
	Limiter.TryAuthorize(0.0);
	Limiter.TryAuthorize(0.125);
	Limiter.TryAuthorize(0.25);
	for (double Time = 0.375; Time < 1.0; Time += 0.125)
	{
		TestFalse(TEXT("Blocked while the window is full"), Limiter.TryAuthorize(Time));
	}
	TestTrue(TEXT("The refusals did not push the window: first one expires at 1.0"), Limiter.TryAuthorize(1.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlashLimiterReduceFlashingTest, "CenizaYLuz.Logic.Flash.ReduceFlashing", CENIZA_LOGIC_TEST_FLAGS)
bool FFlashLimiterReduceFlashingTest::RunTest(const FString& Parameters)
{
	FFlashLimiter Limiter;
	Limiter.SetReduceFlashing(true);
	TestTrue(TEXT("Option is stored"), Limiter.IsReduceFlashing());
	for (int32 Index = 0; Index < 10; ++Index)
	{
		TestFalse(TEXT("No flash with Reduce flashing"), Limiter.TryAuthorize(Index * 10.0));
	}

	Limiter.SetReduceFlashing(false);
	TestTrue(TEXT("Flashes come back when the option is off"), Limiter.TryAuthorize(200.0));
	Limiter.SetReduceFlashing(true);
	TestFalse(TEXT("And go away again"), Limiter.TryAuthorize(300.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlashLimiterClockTest, "CenizaYLuz.Logic.Flash.ClockEdgeCases", CENIZA_LOGIC_TEST_FLAGS)
bool FFlashLimiterClockTest::RunTest(const FString& Parameters)
{
	FFlashLimiter Limiter;
	Limiter.TryAuthorize(5.0);
	Limiter.TryAuthorize(5.125);
	Limiter.TryAuthorize(5.25);
	TestFalse(TEXT("A clock that goes backwards does not open room"), Limiter.TryAuthorize(1.0));
	TestFalse(TEXT("NaN time is refused"), Limiter.TryAuthorize(std::numeric_limits<double>::quiet_NaN()));

	Limiter.Reset();
	TestTrue(TEXT("Reset forgets the flashes"), Limiter.TryAuthorize(1.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFlashLimiterRandomTimesTest, "CenizaYLuz.Logic.Flash.NeverOverLimitWithRandomTimes", CENIZA_LOGIC_TEST_FLAGS)
bool FFlashLimiterRandomTimesTest::RunTest(const FString& Parameters)
{
	FRng Rng(31337);
	FFlashLimiter Limiter;
	TArray<double> Authorized;
	double Now = 0.0;
	for (int32 Index = 0; Index < 5000; ++Index)
	{
		Now += Rng.NextFloat() * 0.4;
		const bool bAuthorized = Limiter.TryAuthorize(Now);

		int32 InWindow = 0;
		for (const double Time : Authorized)
		{
			InWindow += (Now - Time < FlashWindowSeconds) ? 1 : 0;
		}
		if (bAuthorized)
		{
			TestTrue(TEXT("Authorizing keeps at most 3 in the window"), InWindow + 1 <= MaxFlashesPerWindow);
			Authorized.Add(Now);
		}
		else
		{
			TestEqual(TEXT("A refusal only happens with the window full"), InWindow, MaxFlashesPerWindow);
		}
	}
	TestTrue(TEXT("Some flashes were authorized"), Authorized.Num() > 100);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
