#include "CenizaCameraShake.h"

namespace Ceniza
{
	void FCameraShake::Start(const FShakeParams& Params, bool bReduceMotion)
	{
		if (bReduceMotion || !(Params.Strength > 0.0) || !(Params.Duration > 0.0) || !FMath::IsFinite(Params.Strength) ||
			!FMath::IsFinite(Params.Duration))
		{
			return;
		}
		Active = Params;
		Time = 0.0;
		Direction = -Direction;
		bActive = true;
	}

	FVector2D FCameraShake::Advance(double Dt)
	{
		if (!bActive || !(Dt > 0.0))
		{
			return FVector2D::ZeroVector;
		}
		Time += Dt;
		if (Time >= Active.Duration)
		{
			bActive = false;
			return FVector2D::ZeroVector;
		}
		// The push fades out smoothly (squared), so there is no jump at the start of the end.
		const double Left = 1.0 - Time / Active.Duration;
		const double Envelope = Left * Left;
		const double Phase = UE_DOUBLE_TWO_PI * ShakeFrequencyHz * Time;
		const double Wave = Active.Strength * Envelope;
		return FVector2D(
			Direction * Wave * FMath::Sin(Phase), ShakeVerticalFraction * Wave * FMath::Cos(Phase) - ShakeVerticalFraction * Wave);
	}

	void FCameraShake::Cancel()
	{
		bActive = false;
		Time = 0.0;
	}
} // namespace Ceniza
