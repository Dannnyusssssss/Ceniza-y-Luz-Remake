#include "CenizaFace.h"

namespace Ceniza
{
	void FFace::Reset()
	{
		*this = FFace();
	}

	double FFace::DrawInterval(const FFaceParams& Params, FRng& Rng) const
	{
		const double Low = FMath::Max(Params.BlinkIntervalMin, 0.0);
		const double High = FMath::Max(Params.BlinkIntervalMax, Low);
		return Low + (High - Low) * static_cast<double>(Rng.NextFloat());
	}

	EFaceExpression FFace::Step(const FFaceInput& Input, const FFaceParams& Params, FRng& Rng, double Dt)
	{
		const double SafeDt = FMath::IsFinite(Dt) && Dt > 0.0 ? Dt : 0.0;
		if (!bScheduled)
		{
			bScheduled = true;
			UntilBlink = DrawInterval(Params, Rng);
		}

		if (BlinkLeft > 0.0)
		{
			BlinkLeft = FMath::Max(BlinkLeft - SafeDt, 0.0);
		}
		else
		{
			UntilBlink -= SafeDt;
			if (UntilBlink <= 0.0)
			{
				// The next wait is drawn now and starts to count when the eyes open again.
				BlinkLeft = FMath::Max(Params.BlinkDuration, 0.0);
				UntilBlink = DrawInterval(Params, Rng);
			}
		}

		if (Input.bHitWindowOpen || Input.bHurt)
		{
			EffortLeft = FMath::Max(Params.EffortHold, 0.0);
			Expression = EFaceExpression::Effort;
		}
		else if (EffortLeft > 0.0)
		{
			EffortLeft = FMath::Max(EffortLeft - SafeDt, 0.0);
			Expression = EffortLeft > 0.0 ? EFaceExpression::Effort : (BlinkLeft > 0.0 ? EFaceExpression::Blink : EFaceExpression::Neutral);
		}
		else
		{
			Expression = BlinkLeft > 0.0 ? EFaceExpression::Blink : EFaceExpression::Neutral;
		}
		return Expression;
	}
} // namespace Ceniza
