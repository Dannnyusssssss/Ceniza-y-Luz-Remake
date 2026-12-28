#include "CenizaTestFlags.h"
#include "CenizaTravel.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	/** Drives a journey on an injected clock at 60 frames a second, as the game layer would. */
	struct FTrip
	{
		FTravelTimeline Line;
		double Now = 100.0;
		double StartedAt = 100.0;
		double ControlAt = -1.0;
		double BannerAt = -1.0;
		double FinishedAt = -1.0;
		double LoadDueAt = -1.0;
		int32 LoadsDue = 0;
		/** Seconds the level change blocks the game. */
		double LoadSeconds = 0.0;
		/** The destination is never reported (a test drives it by hand). */
		bool bNeverReady = false;

		bool Start(ETravelKind Kind, bool bReduceMotion = false, bool bReduceFlashing = false)
		{
			StartedAt = Now;
			ControlAt = BannerAt = FinishedAt = LoadDueAt = -1.0;
			return Line.Start({Kind, bReduceMotion, bReduceFlashing}, Now);
		}

		double At() const { return Now - StartedAt; }

		void Frame(double Delta = 1.0 / 60.0)
		{
			Now += Delta;
			const FTravelSignals Signals = Line.Advance(Now);
			if (Signals.bLoadDue)
			{
				++LoadsDue;
				LoadDueAt = At();
				Now += LoadSeconds;
				if (!bNeverReady)
				{
					Line.NotifyReady();
				}
			}
			ControlAt = Signals.bControlReturned ? At() : ControlAt;
			BannerAt = Signals.bBannerStarted ? At() : BannerAt;
			FinishedAt = Signals.bFinished ? At() : FinishedAt;
		}

		void RunTo(double Seconds)
		{
			while (At() < Seconds - 1e-6)
			{
				Frame();
			}
		}

		void RunUntilIdle()
		{
			for (int32 Guard = 0; Guard < 6000 && Line.GetPhase() != ETravelPhase::Idle; ++Guard)
			{
				Frame();
			}
		}
	};

	/** A frame at 60 Hz: the tolerance of a time measured by frames (a few phases can round up). */
	constexpr double FrameSlack = 0.06;
} // namespace

#define CENIZA_TRAVEL_TEST(ClassName, PrettyName)                                                                                          \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(ClassName, PrettyName, CENIZA_LOGIC_TEST_FLAGS)                                                       \
	bool ClassName::RunTest(const FString& Parameters)

CENIZA_TRAVEL_TEST(FTravelFullLineTest, "CenizaYLuz.Logic.Travel.TimesOfACompleteJourney")
{
	FTrip Trip;
	TestTrue(TEXT("Starts"), Trip.Start(ETravelKind::Exit));
	TestTrue(TEXT("Walks out first"), Trip.Line.GetPhase() == ETravelPhase::Leaving && Trip.Line.WalksOut());
	TestTrue(TEXT("Locked at once"), Trip.Line.IsControlLocked());
	Trip.RunTo(0.25);
	TestEqual(TEXT("HUD gone at 0.20"), Trip.Line.GetHudAlpha(), 0.0);
	TestEqual(TEXT("Nothing covered yet"), Trip.Line.GetCoverAlpha(), 0.0);
	Trip.RunTo(0.55);
	TestTrue(TEXT("Covering"), Trip.Line.GetPhase() == ETravelPhase::Covering);
	TestTrue(TEXT("Half covered"), FMath::IsNearlyEqual(Trip.Line.GetCoverAlpha(), 0.5, 0.1));
	Trip.RunTo(0.85);
	TestTrue(TEXT("Card from 0.80"), Trip.Line.GetPhase() == ETravelPhase::Card);
	TestEqual(TEXT("Covered"), Trip.Line.GetCoverAlpha(), 1.0);
	Trip.RunTo(1.30);
	TestEqual(TEXT("One level change"), Trip.LoadsDue, 1);
	TestTrue(TEXT("Asked for with the card whole (from 1.25)"), FMath::IsNearlyEqual(Trip.LoadDueAt, 1.25, FrameSlack));
	TestEqual(TEXT("Card readable"), Trip.Line.GetCardAlpha(), 1.0);
	Trip.RunTo(3.40);
	TestTrue(TEXT("The card stays its 2.40 s"), Trip.Line.GetPhase() == ETravelPhase::Card);
	Trip.RunTo(3.55);
	TestTrue(TEXT("Card leaves at 3.45"), Trip.Line.GetPhase() == ETravelPhase::Uncovering && Trip.Line.WalksIn());
	Trip.RunUntilIdle();
	TestTrue(TEXT("Control at 4.30"), FMath::IsNearlyEqual(Trip.ControlAt, 4.30, FrameSlack));
	TestTrue(TEXT("Name at 4.50"), FMath::IsNearlyEqual(Trip.BannerAt, 4.50, FrameSlack));
	TestTrue(TEXT("All gone at 8.05"), FMath::IsNearlyEqual(Trip.FinishedAt, 8.05, FrameSlack));
	TestEqual(TEXT("HUD back"), Trip.Line.GetHudAlpha(), 1.0);
	return true;
}

CENIZA_TRAVEL_TEST(FTravelSkipTest, "CenizaYLuz.Logic.Travel.SkippingTheCard")
{
	FTrip Trip;
	Trip.Start(ETravelKind::Exit);
	Trip.RunTo(1.55);
	TestFalse(TEXT("Not before 1.65"), Trip.Line.CanSkip() || Trip.Line.Skip());
	Trip.RunTo(1.66);
	TestTrue(TEXT("From 1.65"), Trip.Line.CanSkip());
	TestTrue(TEXT("Skips"), Trip.Line.Skip());
	TestFalse(TEXT("Only once"), Trip.Line.Skip());
	Trip.RunUntilIdle();
	TestTrue(TEXT("Control at 2.50"), FMath::IsNearlyEqual(Trip.ControlAt, 2.50, FrameSlack));

	// Without the destination ready there is nothing to skip to.
	FTrip Waiting;
	Waiting.bNeverReady = true;
	Waiting.Start(ETravelKind::Exit);
	Waiting.RunTo(6.0);
	TestFalse(TEXT("Not ready, not skippable"), Waiting.Line.CanSkip() || Waiting.Line.Skip());
	TestTrue(TEXT("The card waits"), Waiting.Line.GetPhase() == ETravelPhase::Card);
	Waiting.Line.NotifyReady();
	Waiting.RunUntilIdle();
	TestTrue(TEXT("Then it goes on"), FMath::IsNearlyEqual(Waiting.ControlAt, 6.85, FrameSlack));
	return true;
}

CENIZA_TRAVEL_TEST(FTravelSlowLoadTest, "CenizaYLuz.Logic.Travel.ASlowLoadDoesNotEatTheAnimation")
{
	FTrip Trip;
	Trip.LoadSeconds = 5.0;
	Trip.Start(ETravelKind::Exit);
	Trip.RunTo(6.3);
	TestEqual(TEXT("Loaded once"), Trip.LoadsDue, 1);
	// The first frame after the block is as long as the block.
	TestTrue(TEXT("The card is not skipped over"), Trip.Line.GetPhase() != ETravelPhase::Banner);
	Trip.RunUntilIdle();
	TestTrue(TEXT("Control at the end of the load + 0.85"), FMath::IsNearlyEqual(Trip.ControlAt, 1.25 + 5.0 + 0.85, FrameSlack));

	// A spike in any other phase counts as one short frame.
	FTrip Spike;
	Spike.Start(ETravelKind::Exit);
	Spike.RunTo(3.55);
	TestTrue(TEXT("Uncovering"), Spike.Line.GetPhase() == ETravelPhase::Uncovering);
	Spike.Frame(8.0);
	Spike.Frame(8.0);
	TestTrue(TEXT("Still opening"), Spike.Line.IsControlLocked() && Spike.Line.GetCoverAlpha() > 0.5);
	return true;
}

CENIZA_TRAVEL_TEST(FTravelCalmTest, "CenizaYLuz.Logic.Travel.ReduceFlashingAndReduceMotion")
{
	FTrip Calm;
	Calm.Start(ETravelKind::Exit, false, true);
	Calm.RunUntilIdle();
	TestTrue(TEXT("Longer fades: control at 4.80"), FMath::IsNearlyEqual(Calm.ControlAt, 4.80, FrameSlack));

	FTrip Still;
	Still.Start(ETravelKind::Exit, true, false);
	Still.RunTo(0.9);
	TestEqual(TEXT("The thread is whole at once"), Still.Line.GetThreadProgress(), 1.0);
	TestEqual(TEXT("The name does not grow"), Still.Line.GetBannerGrowth(), 1.0);
	Still.RunUntilIdle();
	TestTrue(TEXT("Same times"), FMath::IsNearlyEqual(Still.ControlAt, 4.30, FrameSlack));
	return true;
}

CENIZA_TRAVEL_TEST(FTravelKindsTest, "CenizaYLuz.Logic.Travel.WhatEachJourneyShows")
{
	FTrip Trip;
	Trip.Start(ETravelKind::Respawn);
	TestTrue(TEXT("Respawn: no walk out"), Trip.Line.GetPhase() == ETravelPhase::Covering && !Trip.Line.WalksOut());
	Trip.RunUntilIdle();
	TestTrue(TEXT("Respawn: the walk out is saved"), FMath::IsNearlyEqual(Trip.ControlAt, 4.0, FrameSlack));
	TestTrue(TEXT("Respawn: has its name"), Trip.BannerAt > 0.0);

	Trip.Start(ETravelKind::Resume);
	TestFalse(TEXT("Resume: no walk out"), Trip.Line.WalksOut());
	Trip.RunTo(3.3);
	TestTrue(TEXT("Resume: walks in"), Trip.Line.WalksIn());
	Trip.RunUntilIdle();
	TestTrue(TEXT("Resume: has its name"), Trip.BannerAt > 0.0);

	for (const ETravelKind Kind : {ETravelKind::Practice, ETravelKind::Title})
	{
		Trip.Start(Kind);
		TestFalse(TEXT("Nothing to read"), Trip.Line.HasReading());
		Trip.RunTo(1.0);
		TestFalse(TEXT("No walk, nothing to skip"), Trip.Line.WalksIn() || Trip.Line.CanSkip());
		Trip.RunUntilIdle();
		TestTrue(TEXT("No minimum: control at about 1.82"), FMath::IsNearlyEqual(Trip.ControlAt, 1.82, 2.0 * FrameSlack));
		TestTrue(TEXT("No name"), Trip.BannerAt < 0.0);
	}
	return true;
}

CENIZA_TRAVEL_TEST(FTravelFailureTest, "CenizaYLuz.Logic.Travel.ADestinationThatDoesNotOpen")
{
	FTrip Trip;
	Trip.bNeverReady = true;
	Trip.Start(ETravelKind::Exit);
	Trip.RunTo(1.30);
	TestTrue(TEXT("Fails while on the way"), Trip.Line.Fail());
	TestTrue(TEXT("Says so"), Trip.Line.HasFailed() && Trip.Line.GetPhase() == ETravelPhase::Failed);
	TestEqual(TEXT("Never ink without words"), Trip.Line.GetCardAlpha(), 1.0);
	Trip.RunTo(10.0);
	TestTrue(TEXT("Waits for the way back"), Trip.Line.GetPhase() == ETravelPhase::Failed);
	Trip.Line.NotifyReady();
	Trip.Frame();
	TestTrue(TEXT("Read long enough already"), Trip.Line.GetPhase() == ETravelPhase::Uncovering && !Trip.Line.WalksIn());
	Trip.RunUntilIdle();
	TestTrue(TEXT("Control comes back"), Trip.ControlAt > 0.0);
	TestTrue(TEXT("Without the name of anywhere"), Trip.BannerAt < 0.0);

	// Skipped once it can be.
	Trip.Start(ETravelKind::Exit);
	Trip.RunTo(1.30);
	Trip.Line.Fail();
	Trip.Line.NotifyReady();
	TestFalse(TEXT("Not at once"), Trip.Line.Skip());
	Trip.RunTo(2.0);
	TestTrue(TEXT("After a moment"), Trip.Line.Skip());
	Trip.RunUntilIdle();
	TestTrue(TEXT("Shorter"), Trip.ControlAt < 3.0);

	FTrip Late;
	Late.Start(ETravelKind::Exit);
	Late.RunTo(4.0);
	TestFalse(TEXT("Too late to fail once arriving"), Late.Line.Fail());
	return true;
}

CENIZA_TRAVEL_TEST(FTravelChainedTest, "CenizaYLuz.Logic.Travel.OneJourneyAtATime")
{
	FTrip Trip;
	Trip.Start(ETravelKind::Exit);
	for (const double When : {0.1, 0.5, 2.0, 3.6, 4.0})
	{
		Trip.RunTo(When);
		TestFalse(FString::Printf(TEXT("Refused at %.1f"), When), Trip.Line.Start({ETravelKind::Exit, false, false}, Trip.Now));
	}
	Trip.RunTo(5.0);
	TestTrue(TEXT("The name is up and control is back"), Trip.Line.IsBannerUp() && !Trip.Line.IsControlLocked());
	TestTrue(TEXT("A new journey takes over"), Trip.Start(ETravelKind::Exit));
	TestTrue(TEXT("From the beginning"), Trip.Line.GetPhase() == ETravelPhase::Leaving && !Trip.Line.IsBannerUp());
	Trip.RunUntilIdle();
	TestTrue(TEXT("Same times again"), FMath::IsNearlyEqual(Trip.ControlAt, 4.30, FrameSlack));
	return true;
}

CENIZA_TRAVEL_TEST(FTravelBannerTest, "CenizaYLuz.Logic.Travel.TheNameLeavesQuickly")
{
	FTrip Trip;
	Trip.Start(ETravelKind::Exit);
	Trip.RunTo(5.5);
	TestEqual(TEXT("Readable"), Trip.Line.GetBannerAlpha(), 1.0);
	Trip.Line.DismissBanner();
	Trip.RunTo(5.6);
	TestTrue(TEXT("Fading"), Trip.Line.GetBannerAlpha() > 0.0 && Trip.Line.GetBannerAlpha() < 1.0);
	Trip.RunUntilIdle();
	TestTrue(TEXT("Gone in 0.20 s"), FMath::IsNearlyEqual(Trip.FinishedAt, 5.70, FrameSlack));

	// Dismissed before it appears, it never does.
	Trip.Start(ETravelKind::Exit);
	Trip.RunTo(4.35);
	TestTrue(TEXT("About to appear"), Trip.Line.IsBannerUp());
	Trip.Line.DismissBanner();
	TestFalse(TEXT("Not coming"), Trip.Line.IsBannerUp());
	Trip.RunUntilIdle();
	TestTrue(TEXT("Never shown"), Trip.BannerAt < 0.0);
	return true;
}

#endif
