#pragma once

#include "CoreMinimal.h"

/*
 * What the body shows when something holds it back. The logic of the motion asks for a velocity and the engine moves the body as
 * far as walls and rocks let it; if the legs kept running at the asked speed, the stride would reach into what stands in front.
 * This compares both and says how much of the asked speed to show. Only the picture changes: the velocity asked for is untouched.
 */
namespace Ceniza
{
	/** A body that moved at least this share of what was asked was not held back (steps and engine rounding stay under it). */
	inline constexpr double FreeMoveShare = 0.95;

	class CENIZALOGIC_API FBlockedMotion
	{
	public:
		/** Free, nothing lowered. */
		void Reset();

		/**
		 * Once per frame: the speed asked of the body and the speed it really had (cm/s). An asked speed under MinSpeed says
		 * nothing about obstacles, so what was known stays: letting go of the keys against a wall does not restart the stride.
		 */
		void Observe(double AskedSpeed, double MovedSpeed, double MinSpeed);

		/**
		 * One logic step. A held-back body loses speed (and lowers what it carries) over FadeTime seconds, without flickering;
		 * a free one has its whole speed back at once. bAtRest is true while the pose is standing or moving (no roll, swing...).
		 */
		void Step(double Dt, double FadeTime, bool bAtRest);

		/** Share of the asked speed the legs should show, 0 to 1. */
		double GetSpeedShare() const { return Share; }

		/** How much to lower what the hand carries so that it does not go through what holds the body back, 0 to 1. */
		double GetLowered() const { return Lowered; }

	private:
		double Observed = 1.0;
		double Share = 1.0;
		double Lowered = 0.0;
	};
} // namespace Ceniza
