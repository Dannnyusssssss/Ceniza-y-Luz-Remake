#pragma once

#include "CoreMinimal.h"

/*
 * The time line of the short opening with the logotype, shown once each time the game starts: ash that fades away, the logotype
 * and a spark of light that comes on; then they go out and the ink opens onto the title. It comes before the photosensitivity
 * notice, so it has to be safe for everybody: its light rises once, gradually, stays and only falls when the layer goes; there
 * is no flash and nothing pulses.
 */
namespace Ceniza
{
	/** The design's times, in seconds. */
	struct FBootIntroTiming
	{
		/** The whole opening when nobody skips it. */
		double Total = 2.4;
		double LogoIn = 0.5;
		/** The spark: when it starts to come on and how long it takes. */
		double SparkStart = 0.5;
		double SparkRise = 0.6;
		/** With "Reduce flashing" it comes on more slowly, with no halo. */
		double CalmSparkRise = 1.0;
		/** The ash is gone by then. */
		double AshEnd = 1.6;
		/**
		 * At the end, and after a skip: first what is on the ink goes out, then the ink opens. One after the other, so the
		 * logotype never crosses the words of what comes next.
		 */
		double ContentOut = 0.3;
		double Out = 0.4;
		/** Longest frame counted, so a hitch while loading does not swallow it. */
		double MaxStep = 0.1;
	};

	struct FBootIntroOptions
	{
		bool bReduceMotion = false;
		bool bReduceFlashing = false;
	};

	/** What is on screen at a moment. All from 0 to 1. */
	struct FBootIntroFrame
	{
		/** Opacity of the whole layer over the title. */
		float Layer = 1.0f;
		float Logo = 0.0f;
		float Spark = 0.0f;
		float Halo = 0.0f;
		/** Opacity of the flakes of ash (none with "Reduce motion"). */
		float Ash = 0.0f;
		/** How far the flakes have travelled. */
		float Drift = 0.0f;
	};

	class CENIZALOGIC_API FBootIntro
	{
	public:
		void Start(const FBootIntroOptions& InOptions, const FBootIntroTiming& InTiming = FBootIntroTiming());

		void Advance(double DeltaSeconds);

		/** The player wants to go on: what is on screen stops where it is and leaves as at the end. */
		void Skip();

		bool IsRunning() const { return bStarted && Elapsed < Timing.Total; }

		bool WasSkipped() const { return bSkipped; }

		double GetElapsed() const { return Elapsed; }

		FBootIntroFrame Evaluate() const;

	private:
		FBootIntroTiming Timing;
		FBootIntroOptions Options;
		double Elapsed = 0.0;
		/** The moment the content stopped at, after a skip. */
		double SkippedAt = 0.0;
		bool bSkipped = false;
		bool bStarted = false;
	};
} // namespace Ceniza
