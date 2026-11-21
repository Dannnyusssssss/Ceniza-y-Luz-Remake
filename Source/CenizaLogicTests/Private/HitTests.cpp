#include "CenizaCameraShake.h"
#include "CenizaFixedStep.h"
#include "CenizaFlashLimiter.h"
#include "CenizaHit.h"
#include "CenizaTestFlags.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	FDummyParams DummyParams()
	{
		FDummyParams Params;
		Params.MaxHealth = 120.0;
		Params.Radius = 50.0;
		Params.ResetDelay = 2.0;
		return Params;
	}

	int32 CountType(const TArray<FLogicEvent>& Events, ELogicEventType Type)
	{
		int32 Count = 0;
		for (const FLogicEvent& Event : Events)
		{
			Count += Event.Type == Type ? 1 : 0;
		}
		return Count;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrikeZoneTest, "CenizaYLuz.Logic.Hit.StrikeZone", CENIZA_LOGIC_TEST_FLAGS)
bool FStrikeZoneTest::RunTest(const FString& Parameters)
{
	const FVector2D Origin(100.0, -50.0);
	constexpr double Range = 190.0;
	constexpr double HalfArc = 1.1;
	constexpr double Radius = 50.0;

	TestTrue(TEXT("In front, close"), IsInStrikeZone(Origin, 0.0, Origin + FVector2D(120.0, 0.0), Radius, Range, HalfArc));
	TestTrue(TEXT("In front, at the reach of the blade plus the body"),
		IsInStrikeZone(Origin, 0.0, Origin + FVector2D(Range + Radius - 1.0, 0.0), Radius, Range, HalfArc));
	TestFalse(
		TEXT("Just out of reach"), IsInStrikeZone(Origin, 0.0, Origin + FVector2D(Range + Radius + 1.0, 0.0), Radius, Range, HalfArc));
	TestFalse(TEXT("Behind"), IsInStrikeZone(Origin, 0.0, Origin + FVector2D(-100.0, 0.0), Radius, Range, HalfArc));
	TestFalse(TEXT("Beside, outside the cone"), IsInStrikeZone(Origin, 0.0, Origin + FVector2D(10.0, 120.0), Radius, Range, HalfArc));
	TestTrue(TEXT("Inside the cone edge"), IsInStrikeZone(Origin, 0.0, Origin + FVector2D(60.0, 100.0), Radius, Range, HalfArc));

	// The facing matters: the same target is hit when the attacker turns toward it.
	TestFalse(TEXT("Facing away"), IsInStrikeZone(Origin, UE_DOUBLE_PI, Origin + FVector2D(120.0, 0.0), Radius, Range, HalfArc));
	TestTrue(TEXT("Facing +Y"), IsInStrikeZone(Origin, UE_DOUBLE_HALF_PI, Origin + FVector2D(0.0, 120.0), Radius, Range, HalfArc));
	// The angle wraps: facing 3.0 rad, target at -3.0 rad (0.28 rad apart).
	TestTrue(TEXT("The cone wraps around PI"),
		IsInStrikeZone(FVector2D::ZeroVector, 3.0, FVector2D(FMath::Cos(-3.0), FMath::Sin(-3.0)) * 100.0, Radius, Range, HalfArc));

	TestTrue(TEXT("A target on top of the attacker is always hit"),
		IsInStrikeZone(Origin, 2.0, Origin + FVector2D(10.0, 0.0), Radius, Range, 0.2));

	const double NaN = std::numeric_limits<double>::quiet_NaN();
	TestFalse(TEXT("Not a number is a miss"), IsInStrikeZone(Origin, NaN, Origin + FVector2D(100.0, 0.0), Radius, Range, HalfArc));
	TestFalse(TEXT("Not a number position is a miss"), IsInStrikeZone(Origin, 0.0, FVector2D(NaN, 0.0), Radius, Range, HalfArc));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDummyHitsTest, "CenizaYLuz.Logic.Hit.DummyDamageAndReset", CENIZA_LOGIC_TEST_FLAGS)
bool FDummyHitsTest::RunTest(const FString& Parameters)
{
	const FDummyParams Params = DummyParams();
	FDummy Dummy;
	Dummy.Reset(Params, 7);
	TArray<FLogicEvent> Events;
	TestEqual(TEXT("Full health"), Dummy.GetHealth(), 120.0);

	TestTrue(TEXT("The first swing hurts"), Dummy.ReceiveHit(1, 10.0, 5, Events));
	TestEqual(TEXT("Health went down"), Dummy.GetHealth(), 110.0);
	TestFalse(TEXT("The same swing does not hurt twice"), Dummy.ReceiveHit(1, 10.0, 6, Events));
	TestEqual(TEXT("Health did not change"), Dummy.GetHealth(), 110.0);
	TestEqual(TEXT("One hit event"), CountType(Events, ELogicEventType::HitLanded), 1);
	TestEqual(TEXT("It names the target"), Events[0].TargetId, 7);
	TestEqual(TEXT("It carries the damage"), Events[0].Value, 10.0f);
	TestEqual(TEXT("And the step"), Events[0].Step, static_cast<int64>(5));

	TestFalse(TEXT("No damage, no hit"), Dummy.ReceiveHit(2, 0.0, 7, Events));
	TestFalse(TEXT("Negative damage, no hit"), Dummy.ReceiveHit(2, -5.0, 7, Events));
	TestFalse(TEXT("Not a number, no hit"), Dummy.ReceiveHit(2, std::numeric_limits<double>::quiet_NaN(), 7, Events));
	TestTrue(TEXT("Another swing hurts"), Dummy.ReceiveHit(2, 12.0, 8, Events));
	TestEqual(TEXT("Health 98"), Dummy.GetHealth(), 98.0);

	// The last blow takes what is left, never more, and knocks it down.
	TestTrue(TEXT("A strong blow"), Dummy.ReceiveHit(3, 500.0, 9, Events));
	TestEqual(TEXT("Zero health"), Dummy.GetHealth(), 0.0);
	TestTrue(TEXT("Down"), Dummy.IsDown());
	TestEqual(TEXT("The event carries only the health that was left"), Events.Last().Value, 98.0f);
	TestEqual(TEXT("It was defeated once"), CountType(Events, ELogicEventType::EntityDefeated), 1);
	TestFalse(TEXT("A dummy that is down takes no hits"), Dummy.ReceiveHit(4, 10.0, 10, Events));

	// It stands up by itself after the reset delay, with full health.
	Dummy.Advance(1.9, Params);
	TestTrue(TEXT("Still down before the delay"), Dummy.IsDown());
	Dummy.Advance(0.2, Params);
	TestFalse(TEXT("Standing again"), Dummy.IsDown());
	TestEqual(TEXT("With full health"), Dummy.GetHealth(), 120.0);
	TestTrue(TEXT("And it can be hit again"), Dummy.ReceiveHit(5, 10.0, 11, Events));

	// A standing dummy does not change with time.
	FDummy Standing;
	Standing.Reset(Params, 1);
	Standing.Advance(10.0, Params);
	TestEqual(TEXT("Time alone does nothing"), Standing.GetHealth(), 120.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraShakeTest, "CenizaYLuz.Logic.Feedback.CameraShake", CENIZA_LOGIC_TEST_FLAGS)
bool FCameraShakeTest::RunTest(const FString& Parameters)
{
	FShakeParams Params;
	Params.Duration = 0.15;
	Params.Strength = 8.0;

	FCameraShake Shake;
	TestTrue(TEXT("Still when not started"), Shake.Advance(FixedStepSeconds).IsZero());

	Shake.Start(Params, false);
	TestTrue(TEXT("Active"), Shake.IsActive());
	double Peak = 0.0;
	int32 Steps = 0;
	while (Shake.IsActive() && Steps < 100)
	{
		const FVector2D Offset = Shake.Advance(FixedStepSeconds);
		Peak = FMath::Max(Peak, FMath::Max(FMath::Abs(Offset.X), FMath::Abs(Offset.Y)));
		TestTrue(TEXT("Never beyond the strength"), FMath::Abs(Offset.X) <= 8.0 + 1e-9 && FMath::Abs(Offset.Y) <= 8.0 + 1e-9);
		++Steps;
	}
	TestTrue(TEXT("It ends after about 0.15 s"), Steps >= 8 && Steps <= 10);
	TestTrue(TEXT("It moved the camera a little"), Peak > 0.5);
	TestTrue(TEXT("It leaves no offset behind"), Shake.Advance(FixedStepSeconds).IsZero());

	// With "Reduce motion" there is no shake at all.
	FCameraShake Reduced;
	Reduced.Start(Params, true);
	TestFalse(TEXT("Reduce motion: never active"), Reduced.IsActive());
	TestTrue(TEXT("Reduce motion: no offset"), Reduced.Advance(FixedStepSeconds).IsZero());

	// Turning "Reduce motion" on during a shake stops it at once.
	FCameraShake Running;
	Running.Start(Params, false);
	Running.Advance(FixedStepSeconds);
	Running.Cancel();
	TestFalse(TEXT("Cancelled"), Running.IsActive());
	TestTrue(TEXT("No offset after cancelling"), Running.Advance(FixedStepSeconds).IsZero());

	// Zero or invalid data means no shake.
	FShakeParams NoStrength = Params;
	NoStrength.Strength = 0.0;
	FCameraShake Zero;
	Zero.Start(NoStrength, false);
	TestFalse(TEXT("Zero strength: no shake"), Zero.IsActive());
	FShakeParams Bad = Params;
	Bad.Duration = std::numeric_limits<double>::quiet_NaN();
	Zero.Start(Bad, false);
	TestFalse(TEXT("Not a number: no shake"), Zero.IsActive());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlashLimiterDataTest, "CenizaYLuz.Logic.Flash.LimitFromData", CENIZA_LOGIC_TEST_FLAGS)
bool FFlashLimiterDataTest::RunTest(const FString& Parameters)
{
	FFlashLimiter Two;
	Two.SetMaxPerWindow(2);
	TestTrue(TEXT("1st"), Two.TryAuthorize(0.0));
	TestTrue(TEXT("2nd"), Two.TryAuthorize(0.125));
	TestFalse(TEXT("A limit of two blocks the third"), Two.TryAuthorize(0.25));

	FFlashLimiter Raised;
	Raised.SetMaxPerWindow(50);
	TestEqual(TEXT("The data can never raise the limit above three"), Raised.GetMaxPerWindow(), MaxFlashesPerWindow);
	FFlashLimiter None;
	None.SetMaxPerWindow(0);
	TestFalse(TEXT("A limit of zero allows nothing"), None.TryAuthorize(0.0));
	None.SetMaxPerWindow(-4);
	TestEqual(TEXT("A negative limit counts as zero"), None.GetMaxPerWindow(), 0);

	// The hit flash goes through the limiter: a fast combo cannot flash more than three times a second.
	FFlashLimiter Combo;
	int32 Shown = 0;
	for (int32 Hit = 0; Hit < 8; ++Hit)
	{
		Shown += Combo.TryAuthorize(Hit * 0.125) ? 1 : 0;
	}
	TestEqual(TEXT("Eight hits in one second show three flashes"), Shown, 3);

	// And with "Reduce flashing" none at all.
	FFlashLimiter Reduced;
	Reduced.SetReduceFlashing(true);
	TestFalse(TEXT("Reduce flashing: no flash"), Reduced.TryAuthorize(0.0));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
