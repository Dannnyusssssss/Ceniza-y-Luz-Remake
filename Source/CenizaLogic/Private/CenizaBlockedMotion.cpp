#include "CenizaBlockedMotion.h"

namespace Ceniza
{
	namespace
	{
		/** Value moved toward Target, taking FadeTime seconds for the whole 0 to 1 range; at once without a time. */
		double BlockedApproach(double Value, double Target, double Dt, double FadeTime)
		{
			if (!(FadeTime > 0.0))
			{
				return Target;
			}
			const double Most = FMath::Max(Dt, 0.0) / FadeTime;
			return Value + FMath::Clamp(Target - Value, -Most, Most);
		}
	} // namespace

	void FBlockedMotion::Reset()
	{
		*this = FBlockedMotion();
	}

	void FBlockedMotion::Observe(double AskedSpeed, double MovedSpeed, double MinSpeed)
	{
		if (!FMath::IsFinite(AskedSpeed) || !FMath::IsFinite(MovedSpeed) || !(AskedSpeed > FMath::Max(MinSpeed, 0.0)))
		{
			return;
		}
		const double Moved = FMath::Clamp(MovedSpeed / AskedSpeed, 0.0, 1.0);
		Observed = Moved >= FreeMoveShare ? 1.0 : Moved;
	}

	void FBlockedMotion::Step(double Dt, double FadeTime, bool bAtRest)
	{
		Share = Observed >= 1.0 ? 1.0 : BlockedApproach(Share, Observed, Dt, FadeTime);
		// The part of the push that goes into the obstacle: all of it head on, about 0.7 at 45 degrees, none when free.
		const double Into = FMath::Sqrt(FMath::Max(1.0 - Share * Share, 0.0));
		Lowered = BlockedApproach(Lowered, bAtRest ? Into : 0.0, Dt, FadeTime);
	}
} // namespace Ceniza
