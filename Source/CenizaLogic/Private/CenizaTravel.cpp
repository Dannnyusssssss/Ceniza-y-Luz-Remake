#include "CenizaTravel.h"

namespace Ceniza
{
	namespace
	{
		/** Tolerance when comparing times built by adding many frames. */
		constexpr double TravelTimeEpsilon = 1e-6;

		bool Reached(double Time, double Limit)
		{
			return Time >= Limit - TravelTimeEpsilon;
		}

		double Share(double Time, double Length)
		{
			return Length > 0.0 ? FMath::Clamp(Time / Length, 0.0, 1.0) : 1.0;
		}
	} // namespace

	bool FTravelTimeline::Start(const FTravelOptions& InOptions, double Now)
	{
		if (IsControlLocked())
		{
			return false;
		}
		Options = InOptions;
		StartedAt = Now;
		LastNow = Now;
		DismissTime = 0.0;
		DismissAlpha = 0.0;
		bLoadAsked = false;
		bReady = false;
		bSkipped = false;
		bFailed = false;
		bBanner = Options.Kind == ETravelKind::Exit || Options.Kind == ETravelKind::Respawn || Options.Kind == ETravelKind::Resume;
		bBannerShown = false;
		bDismissed = false;
		Enter(Options.Kind == ETravelKind::Exit ? ETravelPhase::Leaving : ETravelPhase::Covering, 0.0);
		return true;
	}

	void FTravelTimeline::Enter(ETravelPhase Next, double CarriedOver)
	{
		Phase = Next;
		PhaseTime = FMath::Max(CarriedOver, 0.0);
	}

	double FTravelTimeline::BannerSeconds() const
	{
		return bBanner ? Timing.BannerDelay + Timing.BannerIn + Timing.BannerHold + Timing.BannerOut : Timing.HudIn;
	}

	FTravelSignals FTravelTimeline::Advance(double Now)
	{
		FTravelSignals Signals;
		if (Phase == ETravelPhase::Idle)
		{
			return Signals;
		}
		const double Elapsed = FMath::IsFinite(Now - LastNow) ? FMath::Max(Now - LastNow, 0.0) : 0.0;
		LastNow = FMath::IsFinite(Now) ? Now : LastNow;
		const double Step = FMath::Min(Elapsed, Timing.MaxStep);

		switch (Phase)
		{
			case ETravelPhase::Idle:
				break;
			case ETravelPhase::Leaving:
				PhaseTime += Step;
				if (Reached(PhaseTime, Timing.WalkOut))
				{
					Enter(ETravelPhase::Covering, PhaseTime - Timing.WalkOut);
				}
				break;
			case ETravelPhase::Covering:
				PhaseTime += Step;
				if (Reached(PhaseTime, CoverSeconds()))
				{
					Enter(ETravelPhase::Card, PhaseTime - CoverSeconds());
				}
				break;
			case ETravelPhase::Card:
			{
				// Once the level change was asked for the card stands still: the time of a blocking load is time it was on screen.
				PhaseTime += bLoadAsked ? Elapsed : Step;
				const double Settle = Options.bReduceMotion ? Timing.CardIn : Timing.CardSettle;
				if (!bLoadAsked)
				{
					if (Reached(PhaseTime, Settle))
					{
						bLoadAsked = true;
						Signals.bLoadDue = true;
					}
				}
				else if (bReady && (bSkipped || Reached(PhaseTime - Timing.CardIn, ReadSeconds())))
				{
					Enter(ETravelPhase::Uncovering, 0.0);
				}
				break;
			}
			case ETravelPhase::Failed:
				PhaseTime += Elapsed;
				if (bReady && (bSkipped || Reached(PhaseTime, Timing.CardRead)))
				{
					Enter(ETravelPhase::Uncovering, 0.0);
				}
				break;
			case ETravelPhase::Uncovering:
				PhaseTime += Step;
				if (Reached(PhaseTime, Timing.CardOut))
				{
					Enter(ETravelPhase::Arriving, PhaseTime - Timing.CardOut);
				}
				break;
			case ETravelPhase::Arriving:
				PhaseTime += Step;
				if (Reached(PhaseTime, UncoverSeconds()))
				{
					Enter(ETravelPhase::Banner, PhaseTime - UncoverSeconds());
					Signals.bControlReturned = true;
				}
				break;
			case ETravelPhase::Banner:
				PhaseTime += Step;
				if (bBanner && !bBannerShown && Reached(PhaseTime, Timing.BannerDelay))
				{
					bBannerShown = true;
					Signals.bBannerStarted = true;
				}
				if (bDismissed)
				{
					DismissTime += Step;
				}
				if (Reached(PhaseTime, BannerSeconds()) || (bDismissed && Reached(DismissTime, Timing.BannerQuickOut)))
				{
					Enter(ETravelPhase::Idle, 0.0);
					Signals.bFinished = true;
				}
				break;
		}
		return Signals;
	}

	void FTravelTimeline::NotifyReady()
	{
		if ((Phase == ETravelPhase::Card && bLoadAsked) || Phase == ETravelPhase::Failed)
		{
			bReady = true;
		}
	}

	bool FTravelTimeline::CanSkip() const
	{
		if (!bReady)
		{
			return false;
		}
		if (Phase == ETravelPhase::Card)
		{
			return HasReading() && Reached(PhaseTime - Timing.CardIn, Timing.SkipAfter);
		}
		return Phase == ETravelPhase::Failed && Reached(PhaseTime, Timing.SkipAfter);
	}

	bool FTravelTimeline::Skip()
	{
		if (bSkipped || !CanSkip())
		{
			return false;
		}
		bSkipped = true;
		return true;
	}

	bool FTravelTimeline::Fail()
	{
		if (Phase == ETravelPhase::Failed)
		{
			// The way back could not be opened either: its own attempt starts over.
			bReady = false;
			bSkipped = false;
			PhaseTime = 0.0;
			return true;
		}
		if (Phase != ETravelPhase::Leaving && Phase != ETravelPhase::Covering && Phase != ETravelPhase::Card)
		{
			return false;
		}
		bFailed = true;
		bBanner = false;
		bReady = false;
		bSkipped = false;
		Enter(ETravelPhase::Failed, 0.0);
		return true;
	}

	void FTravelTimeline::DismissBanner()
	{
		if (Phase != ETravelPhase::Banner || !bBanner || bDismissed)
		{
			return;
		}
		if (!bBannerShown)
		{
			// It never appeared: there is nothing to fade out.
			bBanner = false;
			return;
		}
		DismissAlpha = GetBannerAlpha();
		DismissTime = 0.0;
		bDismissed = true;
	}

	void FTravelTimeline::Reset()
	{
		Phase = ETravelPhase::Idle;
		PhaseTime = 0.0;
	}

	bool FTravelTimeline::IsControlLocked() const
	{
		return Phase != ETravelPhase::Idle && Phase != ETravelPhase::Banner;
	}

	bool FTravelTimeline::HasReading() const
	{
		return Options.Kind != ETravelKind::Practice && Options.Kind != ETravelKind::Title;
	}

	bool FTravelTimeline::WalksOut() const
	{
		return Options.Kind == ETravelKind::Exit && (Phase == ETravelPhase::Leaving || Phase == ETravelPhase::Covering);
	}

	bool FTravelTimeline::WalksIn() const
	{
		return !bFailed && HasReading() && (Phase == ETravelPhase::Uncovering || Phase == ETravelPhase::Arriving);
	}

	bool FTravelTimeline::IsBannerUp() const
	{
		return Phase == ETravelPhase::Banner && bBanner;
	}

	double FTravelTimeline::GetCoverAlpha() const
	{
		switch (Phase)
		{
			case ETravelPhase::Covering:
				return Share(PhaseTime, CoverSeconds());
			case ETravelPhase::Card:
			case ETravelPhase::Uncovering:
			case ETravelPhase::Failed:
				return 1.0;
			case ETravelPhase::Arriving:
				return 1.0 - Share(PhaseTime, UncoverSeconds());
			default:
				return 0.0;
		}
	}

	double FTravelTimeline::GetCardAlpha() const
	{
		switch (Phase)
		{
			case ETravelPhase::Card:
				return Share(PhaseTime, Timing.CardIn);
			case ETravelPhase::Failed:
				return 1.0;
			case ETravelPhase::Uncovering:
				return 1.0 - Share(PhaseTime, Timing.CardOut);
			default:
				return 0.0;
		}
	}

	double FTravelTimeline::GetThreadProgress() const
	{
		if (Options.bReduceMotion || Phase == ETravelPhase::Uncovering)
		{
			return 1.0;
		}
		if (Phase != ETravelPhase::Card)
		{
			return 0.0;
		}
		return FMath::SmoothStep(0.0, 1.0, Share(PhaseTime, Timing.CardSettle));
	}

	double FTravelTimeline::GetHudAlpha() const
	{
		switch (Phase)
		{
			case ETravelPhase::Idle:
				return 1.0;
			case ETravelPhase::Leaving:
				return 1.0 - Share(PhaseTime, Timing.HudOut);
			case ETravelPhase::Covering:
				// Out of a zone the HUD left while walking; from a death screen it leaves as the ink comes.
				return Options.Kind == ETravelKind::Respawn ? 1.0 - Share(PhaseTime, Timing.HudOut) : 0.0;
			case ETravelPhase::Banner:
				return Share(PhaseTime, Timing.HudIn);
			default:
				return 0.0;
		}
	}

	double FTravelTimeline::GetBannerAlpha() const
	{
		if (!IsBannerUp())
		{
			return 0.0;
		}
		if (bDismissed)
		{
			return DismissAlpha * (1.0 - Share(DismissTime, Timing.BannerQuickOut));
		}
		const double Time = PhaseTime - Timing.BannerDelay;
		if (Time <= 0.0)
		{
			return 0.0;
		}
		const double OutFrom = Timing.BannerIn + Timing.BannerHold;
		return Time < OutFrom ? Share(Time, Timing.BannerIn) : 1.0 - Share(Time - OutFrom, Timing.BannerOut);
	}

	double FTravelTimeline::GetBannerGrowth() const
	{
		if (Options.bReduceMotion)
		{
			return 1.0;
		}
		return Phase == ETravelPhase::Banner ? Share(PhaseTime - Timing.BannerDelay, Timing.BannerIn) : 0.0;
	}

	double FTravelTimeline::GetWalkOutSeconds() const
	{
		return Timing.WalkOut + CoverSeconds();
	}

	double FTravelTimeline::GetWalkInSeconds() const
	{
		return Timing.CardOut + UncoverSeconds();
	}
} // namespace Ceniza
