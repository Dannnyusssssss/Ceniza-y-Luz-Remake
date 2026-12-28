#include "CenizaAbilityTestWorld.h"
#include "CenizaCatalog.h"
#include "CenizaPulse.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

/* The wait of the Pulse: longer after landing on a foe, as it was for everything else. */

namespace
{
	struct FWaitRun
	{
		FPulseParams Params = PulseNumbers();
		FPulse Pulse;
		TArray<FLogicEvent> Events;
		TArray<FPulseHit> Hits;
		TArray<FPulseTarget> Targets;
		TArray<FBox2D> Solids;
		/** The fraction for the HUD left 0..1, and only rose on the step a hit made the wait longer. */
		bool bFractionSound = true;

		bool Fire(double Yaw = 0.0) { return Pulse.TryFire(FVector2D::ZeroVector, Yaw, 1.0, Params, 0, Events); }

		void Tick()
		{
			const double Before = Pulse.GetCooldown().GetFractionLeft();
			const int32 HitsBefore = Hits.Num();
			Pulse.Advance(TestDt, Params, Solids, Targets, 0, Events, Hits);
			const double After = Pulse.GetCooldown().GetFractionLeft();
			bFractionSound &= After >= 0.0 && After <= 1.0 && (After <= Before || Hits.Num() > HitsBefore);
		}

		/** Steps until it is ready again. */
		int32 StepsToReady()
		{
			int32 Steps = 0;
			while (!Pulse.GetCooldown().IsReady() && Steps < 2000)
			{
				Tick();
				++Steps;
			}
			return Steps;
		}
	};

	FPulseTarget WaitTarget(EPulseTargetKind Kind, double X, int32 Id = 1)
	{
		return {Id, Kind, FVector2D(X, 0.0), 40.0};
	}

	constexpr int32 FiredSteps = 66;
	constexpr int32 CombatSteps = 132;
} // namespace

CENIZA_WORLD_TEST(FPulseCombatWaitTest, "CenizaYLuz.Logic.Pulse.LandingOnAFoeMakesTheWaitLonger")
{
	for (const EPulseTargetKind Kind : {EPulseTargetKind::Enemy, EPulseTargetKind::Boss})
	{
		for (const double Distance : {100.0, 600.0, 1900.0})
		{
			FWaitRun Run;
			Run.Targets = {WaitTarget(Kind, Distance)};
			Run.Fire();
			TestEqual(TEXT("The whole combat wait, counted from the shot"), Run.StepsToReady(), CombatSteps);
			TestEqual(TEXT("It landed"), Run.Hits.Num(), 1);
			TestTrue(TEXT("The fraction stays sound"), Run.bFractionSound);
		}
	}
	FWaitRun Run;
	Run.Targets = {WaitTarget(EPulseTargetKind::Boss, 100.0)};
	Run.Fire();
	Run.Tick();
	TestEqual(TEXT("The HUD shows what is left of the longer wait"), Run.Pulse.GetCooldown().GetFractionLeft(),
		(Run.Params.CombatCooldown - TestDt) / Run.Params.CombatCooldown, 1.0e-6);
	return true;
}

CENIZA_WORLD_TEST(FPulsePuzzleWaitTest, "CenizaYLuz.Logic.Pulse.AnythingElseKeepsTheShortWait")
{
	for (const EPulseTargetKind Kind :
		{EPulseTargetKind::Torch, EPulseTargetKind::Prism, EPulseTargetKind::Crystal, EPulseTargetKind::Projectile})
	{
		FWaitRun Run;
		Run.Targets = {WaitTarget(Kind, 300.0)};
		Run.Fire();
		TestEqual(TEXT("The usual wait"), Run.StepsToReady(), FiredSteps);
		TestEqual(TEXT("It was reached"), Run.Hits.Num(), 1);
	}
	FWaitRun Wall;
	Wall.Solids = {Box(200.0, 0.0, 10.0, 100.0)};
	Wall.Targets = {WaitTarget(EPulseTargetKind::Enemy, 500.0)};
	Wall.Fire();
	TestEqual(TEXT("A wall: the usual wait"), Wall.StepsToReady(), FiredSteps);
	FWaitRun Miss;
	Miss.Fire();
	TestEqual(TEXT("A miss: the usual wait"), Miss.StepsToReady(), FiredSteps);
	return true;
}

CENIZA_WORLD_TEST(FPulsePuzzlePaceTest, "CenizaYLuz.Logic.Pulse.PuzzlesKeepTheirPace")
{
	for (const EPulseTargetKind Kind : {EPulseTargetKind::Torch, EPulseTargetKind::Prism})
	{
		FWaitRun Run;
		for (int32 Piece = 0; Piece < 3; ++Piece)
		{
			Run.Targets = {WaitTarget(Kind, 500.0 + 200.0 * Piece, Piece)};
			TestTrue(TEXT("Ready for the next piece"), Run.Fire());
			for (int32 Step = 0; Step < FiredSteps; ++Step)
			{
				Run.Tick();
			}
		}
		TestEqual(TEXT("Three pieces, one every 1.1 s"), Run.Hits.Num(), 3);
	}
	return true;
}

CENIZA_WORLD_TEST(FPulseTwoShotsTest, "CenizaYLuz.Logic.Pulse.TwoShotsInFlightAndAChangeOfZoneLeaveNothingOdd")
{
	FWaitRun Run;
	// Slow shots and a short wait, so a second one leaves before the first lands.
	Run.Params.Speed = 500.0;
	Run.Params.Cooldown = 0.2;
	Run.Targets = {WaitTarget(EPulseTargetKind::Enemy, 1000.0)};
	Run.Fire(0.0);
	Run.StepsToReady();
	TestTrue(TEXT("The second one"), Run.Fire(UE_DOUBLE_HALF_PI));
	for (int32 Step = 0; Step < 300; ++Step)
	{
		Run.Tick();
	}
	TestEqual(TEXT("The first one landed"), Run.Hits.Num(), 1);
	TestTrue(TEXT("And the wait is over"), Run.Pulse.GetCooldown().IsReady() && Run.Pulse.GetShots().IsEmpty());
	TestTrue(TEXT("The fraction stays sound"), Run.bFractionSound);

	Run.Hits.Reset();
	Run.Fire(0.0);
	Run.Tick();
	Run.Pulse.Reset();
	for (int32 Step = 0; Step < 200; ++Step)
	{
		Run.Tick();
	}
	TestEqual(TEXT("A shot left behind lands nowhere"), Run.Hits.Num(), 0);
	TestTrue(TEXT("Ready"), Run.Pulse.GetCooldown().IsReady() && Run.Pulse.GetCooldown().GetFractionLeft() == 0.0);
	return true;
}

CENIZA_WORLD_TEST(FPulseCombatRangeTest, "CenizaYLuz.Logic.Pulse.TheCombatWaitIsNeverShorterThanTheOther")
{
	const auto Refused = [](double Value)
	{
		FGameCatalog Catalog = MakeAbilityCatalog();
		Catalog.Pulse.CombatCooldown = Value;
		TArray<FString> Errors;
		ValidateCatalog(Catalog, Errors);
		return Errors.ContainsByPredicate([](const FString& Error) { return Error.Contains(TEXT("Pulse.CombatCooldown")); });
	};
	for (const double Bad : {0.0, -1.0, 1.0, 10.1, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()})
	{
		TestTrue(FString::Printf(TEXT("%g is refused"), Bad), Refused(Bad));
	}
	for (const double Good : {1.1, 2.2, 10.0})
	{
		TestFalse(FString::Printf(TEXT("%g is accepted"), Good), Refused(Good));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
