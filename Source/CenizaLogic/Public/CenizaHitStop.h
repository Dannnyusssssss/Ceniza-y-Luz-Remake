#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** The longest a hit stop can last whatever the data says (seconds): a freeze must never feel like a hang. */
	inline constexpr double HitStopAbsoluteMax = 0.2;

	/** Numbers of the hit stop (Data/Balance.csv, group Feedback). */
	struct FHitStopParams
	{
		/** Freeze added by a blow that lands (Feedback.HitStop). */
		double Duration = 0.0;
		/** Longest total freeze (blows in different steps add up to this). Never above HitStopAbsoluteMax. */
		double MaxDuration = HitStopAbsoluteMax;
	};

	/**
	 * The short freeze when a blow lands. Counted in real time (Advance gets the real frame delta), while it lasts the game layer
	 * does not run the logic steps. Several blows in the same logic step count as one; blows in different steps add up to a cap.
	 * "Reduce motion" turns it off completely.
	 */
	class CENIZALOGIC_API FHitStop
	{
	public:
		/**
		 * A blow landed in logic step StepIndex. Does nothing if bReduceMotion is on, the duration is not positive or a number,
		 * or a blow was already requested in the same step.
		 */
		void RequestHit(const FHitStopParams& Params, bool bReduceMotion, int64 StepIndex);

		/** Advances RealDt seconds of real time. */
		void Advance(double RealDt);

		/** Stops at once (the player turned "Reduce motion" on). */
		void Cancel();

		/** True while the logic should be frozen. */
		bool IsActive() const { return Remaining > 0.0; }

		double GetRemaining() const { return Remaining; }

	private:
		double Remaining = 0.0;
		int64 LastRequestStep = TNumericLimits<int64>::Min();
	};
} // namespace Ceniza
