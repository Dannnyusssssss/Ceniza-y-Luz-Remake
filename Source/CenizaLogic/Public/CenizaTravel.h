#pragma once

#include "CoreMinimal.h"

/*
 * The time line of a journey between levels: what is on screen and what is allowed at each moment, from the step out of a
 * zone to the end of the name of the new one. It knows nothing of the engine: the game layer feeds it a clock and two facts
 * (the destination is ready, the player wants to go on) and does what it says.
 */
namespace Ceniza
{
	enum class ETravelPhase : uint8
	{
		Idle,
		/** Walking out of the zone, the HUD fading. */
		Leaving,
		/** The screen closes to ink. */
		Covering,
		/** The travel card; the level changes behind it. */
		Card,
		/** The card goes; the screen is still ink. */
		Uncovering,
		/** The screen opens on the destination, the character already walking. */
		Arriving,
		/** Control is back: the HUD returns and, after a moment, the name of the zone. */
		Banner,
		/** The destination could not be opened: the card says so until the player is back where they came from. */
		Failed,
	};

	/** Why the level changes: it decides what the journey shows. */
	enum class ETravelKind : uint8
	{
		/** Through an exit of a zone. */
		Exit,
		/** Coming back after falling, to a beacon of another zone. */
		Respawn,
		/** A new or saved game, from the menu. */
		Resume,
		/** The practice arena. */
		Practice,
		/** Back to the title. */
		Title,
	};

	/** The design's times, in seconds. */
	struct FTravelTiming
	{
		double WalkOut = 0.30;
		double Cover = 0.50;
		double CalmCover = 0.80;
		double CardIn = 0.25;
		/** The thread of the card crosses once: the level is only changed after it, so the card freezes whole. */
		double CardSettle = 0.45;
		/** Least time the card can be read. */
		double CardRead = 2.40;
		/** Time the card has been readable before it can be skipped. */
		double SkipAfter = 0.60;
		double CardOut = 0.25;
		double Uncover = 0.60;
		double CalmUncover = 0.80;
		double BannerDelay = 0.20;
		double BannerIn = 0.45;
		double BannerHold = 2.60;
		double BannerOut = 0.50;
		double BannerQuickOut = 0.20;
		double HudOut = 0.20;
		double HudIn = 0.25;
		/** Longest frame the animations count: the first one after a blocking load must not swallow them. */
		double MaxStep = 0.10;
	};

	struct FTravelOptions
	{
		ETravelKind Kind = ETravelKind::Exit;
		bool bReduceMotion = false;
		/** "Reduce flashing": longer fades. */
		bool bReduceFlashing = false;
	};

	/** What has just happened in an Advance. */
	struct FTravelSignals
	{
		/** The card is complete: change the level now. */
		bool bLoadDue = false;
		/** The player has the character again. */
		bool bControlReturned = false;
		/** The name of the zone starts to appear. */
		bool bBannerStarted = false;
		/** Nothing of the journey is left on screen. */
		bool bFinished = false;
	};

	class CENIZALOGIC_API FTravelTimeline
	{
	public:
		explicit FTravelTimeline(const FTravelTiming& InTiming = FTravelTiming()) : Timing(InTiming) {}

		/** Starts a journey. False (nothing changes) while another one has the control. */
		bool Start(const FTravelOptions& InOptions, double Now);

		/** Moves on to the time Now. */
		FTravelSignals Advance(double Now);

		/** The destination is there to be seen: loaded, solid and the character on its feet. Ignored before it was asked for. */
		void NotifyReady();

		/** The player wants to go on. True if the card (or the failure) accepts it now. */
		bool Skip();

		/** The destination cannot be opened. True if the journey was still on its way there. */
		bool Fail();

		/** The name of the zone leaves quickly (a conversation, a fight, a menu). */
		void DismissBanner();

		/** Drops the journey at once (the game is closing). */
		void Reset();

		ETravelPhase GetPhase() const { return Phase; }
		ETravelKind GetKind() const { return Options.Kind; }
		/** Seconds of real time since Start. */
		double GetElapsed(double Now) const { return FMath::Max(Now - StartedAt, 0.0); }

		/** The character is not the player's: no input, no pause, no harm, nothing moves against it. */
		bool IsControlLocked() const;
		bool CanSkip() const;
		bool HasFailed() const { return bFailed; }
		bool WalksOut() const;
		bool WalksIn() const;
		/** The name of the zone is on screen or about to be. */
		bool IsBannerUp() const;
		/** The card has words to be read (the arena and the title have none). */
		bool HasReading() const;

		/** How much ink covers the screen, 0 to 1. */
		double GetCoverAlpha() const;
		double GetCardAlpha() const;
		/** The thread of the card, 0 to 1. */
		double GetThreadProgress() const;
		double GetHudAlpha() const;
		double GetBannerAlpha() const;
		/** The threads of the name growing toward each other, 0 to 1. */
		double GetBannerGrowth() const;

		/** Seconds of walking a journey asks for, out of the old zone and into the new one. */
		double GetWalkOutSeconds() const;
		double GetWalkInSeconds() const;

	private:
		double CoverSeconds() const { return Options.bReduceFlashing ? Timing.CalmCover : Timing.Cover; }
		double UncoverSeconds() const { return Options.bReduceFlashing ? Timing.CalmUncover : Timing.Uncover; }
		double ReadSeconds() const { return HasReading() ? Timing.CardRead : 0.0; }
		double BannerSeconds() const;
		void Enter(ETravelPhase Next, double CarriedOver);

		FTravelTiming Timing;
		FTravelOptions Options;
		ETravelPhase Phase = ETravelPhase::Idle;
		/** Seconds in the current phase. */
		double PhaseTime = 0.0;
		double StartedAt = 0.0;
		double LastNow = 0.0;
		double DismissTime = 0.0;
		double DismissAlpha = 0.0;
		bool bLoadAsked = false;
		bool bReady = false;
		bool bSkipped = false;
		bool bFailed = false;
		bool bBanner = false;
		bool bBannerShown = false;
		bool bDismissed = false;
	};
} // namespace Ceniza
