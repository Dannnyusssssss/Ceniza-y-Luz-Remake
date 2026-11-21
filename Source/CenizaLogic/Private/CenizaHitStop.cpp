#include "CenizaHitStop.h"

namespace Ceniza
{
	void FHitStop::RequestHit(const FHitStopParams& Params, bool bReduceMotion, int64 StepIndex)
	{
		if (bReduceMotion || !(Params.Duration > 0.0) || !FMath::IsFinite(Params.Duration) || StepIndex == LastRequestStep)
		{
			return;
		}
		LastRequestStep = StepIndex;
		const double Cap = FMath::Min(FMath::IsFinite(Params.MaxDuration) ? Params.MaxDuration : 0.0, HitStopAbsoluteMax);
		Remaining = FMath::Min(Remaining + Params.Duration, FMath::Max(Cap, 0.0));
	}

	void FHitStop::Advance(double RealDt)
	{
		if (!(RealDt > 0.0) || !FMath::IsFinite(RealDt))
		{
			return;
		}
		Remaining = FMath::Max(Remaining - RealDt, 0.0);
	}

	void FHitStop::Cancel()
	{
		Remaining = 0.0;
	}
} // namespace Ceniza
