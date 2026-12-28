#include "CenizaBootIntro.h"

namespace Ceniza
{
	namespace
	{
		/** From 0 at From to 1 at From + Length, easing in and out. */
		float Rise(double Time, double From, double Length)
		{
			const float Share = static_cast<float>(FMath::Clamp((Time - From) / FMath::Max(Length, UE_DOUBLE_SMALL_NUMBER), 0.0, 1.0));
			return FMath::SmoothStep(0.0f, 1.0f, Share);
		}
	} // namespace

	void FBootIntro::Start(const FBootIntroOptions& InOptions, const FBootIntroTiming& InTiming)
	{
		Options = InOptions;
		Timing = InTiming;
		Elapsed = 0.0;
		SkippedAt = 0.0;
		bSkipped = false;
		bStarted = true;
	}

	void FBootIntro::Advance(double DeltaSeconds)
	{
		if (IsRunning())
		{
			Elapsed = FMath::Min(Timing.Total, Elapsed + FMath::Clamp(DeltaSeconds, 0.0, Timing.MaxStep));
		}
	}

	void FBootIntro::Skip()
	{
		const double LeaveAt = Timing.Total - Timing.Out - Timing.ContentOut;
		if (IsRunning() && !bSkipped && Elapsed < LeaveAt)
		{
			bSkipped = true;
			SkippedAt = Elapsed;
			Elapsed = LeaveAt;
		}
	}

	FBootIntroFrame FBootIntro::Evaluate() const
	{
		FBootIntroFrame Frame;
		const double Content = bSkipped ? SkippedAt : Elapsed;
		const double SparkRise = Options.bReduceFlashing ? Timing.CalmSparkRise : Timing.SparkRise;
		Frame.Layer = 1.0f - Rise(Elapsed, Timing.Total - Timing.Out, Timing.Out);
		const float Lit = 1.0f - Rise(Elapsed, Timing.Total - Timing.Out - Timing.ContentOut, Timing.ContentOut);
		Frame.Logo = Rise(Content, 0.0, Timing.LogoIn) * Lit;
		Frame.Spark = Rise(Content, Timing.SparkStart, SparkRise) * Lit;
		Frame.Halo = Options.bReduceFlashing ? 0.0f : Frame.Spark;
		if (!Options.bReduceMotion)
		{
			Frame.Ash = (1.0f - Rise(Content, 0.0, Timing.AshEnd)) * Lit;
			Frame.Drift = static_cast<float>(FMath::Clamp(Content / FMath::Max(Timing.AshEnd, UE_DOUBLE_SMALL_NUMBER), 0.0, 1.0));
		}
		return Frame;
	}
} // namespace Ceniza
