#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** Numbers of the hit shake (Data/Balance.csv, group Feedback). Duration in seconds, strength in cm. */
	struct FShakeParams
	{
		double Duration = 0.0;
		double Strength = 0.0;
	};

	/** Shake cycles per second. Slow on purpose: a kick that settles, never a buzz. */
	inline constexpr double ShakeFrequencyHz = 6.0;

	/** The vertical bounce is this fraction of the horizontal one. */
	inline constexpr double ShakeVerticalFraction = 0.5;

	/**
	 * A short, small offset of the camera when a blow lands. It never leaves a trace: when it ends the offset is zero.
	 * "Reduce motion" turns it off completely (Start does nothing). The camera is never moved by anything else.
	 */
	class CENIZALOGIC_API FCameraShake
	{
	public:
		/**
		 * Starts a shake (restarts a running one). Does nothing if bReduceMotion is on, or the strength or duration
		 * is not positive or not a number. Every other shake goes the opposite way, so repeated blows do not all push the same side.
		 */
		void Start(const FShakeParams& Params, bool bReduceMotion);

		/** Advances Dt seconds and returns the offset: X to the camera's right, Y up, in cm. Zero when not shaking. */
		FVector2D Advance(double Dt);

		/** Stops at once (the player turned "Reduce motion" on). */
		void Cancel();

		bool IsActive() const { return bActive; }

	private:
		FShakeParams Active;
		double Time = 0.0;
		double Direction = 1.0;
		bool bActive = false;
	};
} // namespace Ceniza
