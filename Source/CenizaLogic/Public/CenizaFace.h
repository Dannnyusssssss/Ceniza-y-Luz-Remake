#pragma once

#include "CoreMinimal.h"

#include "CenizaFixedStep.h"
#include "CenizaRng.h"

namespace Ceniza
{
	/** Numbers of the face (Data/Balance.csv, group Face). Times in seconds. */
	struct FFaceParams
	{
		/** The wait between two blinks is drawn between these two (Face.BlinkIntervalMin, Face.BlinkIntervalMax). */
		double BlinkIntervalMin = 0.0;
		double BlinkIntervalMax = 0.0;
		/** How long the eyes stay closed (Face.BlinkDuration). */
		double BlinkDuration = 0.0;
		/** How long the effort face lasts after the last moment it was asked for (Face.EffortHold). */
		double EffortHold = 0.0;
	};

	/** Index of the expression the face mesh shows. The values are the indices the game layer uses; do not reorder. */
	enum class EFaceExpression : uint8
	{
		Neutral = 0,
		Blink = 1,
		Effort = 2,
	};

	/** What asks for the effort face this step. */
	struct FFaceInput
	{
		/** The blade can hurt in this step (FCombo::IsHitWindowOpen). */
		bool bHitWindowOpen = false;
		/** The character is reacting to a hit. */
		bool bHurt = false;
	};

	/**
	 * Expression of the character's face: neutral, a blink now and then, and an effort face while a blow is swung or a hit is
	 * taken (kept EffortHold after it ends; the effort wins over a blink). Advances in fixed steps. The wait before each blink
	 * comes from the injected seeded FRng, so the same seed gives the same blinks.
	 *
	 * The blink of the eyes is part of the character's look, not a flash of the screen, so "Reduce flashing" does not touch it
	 * and the flash limiter does not count it: it changes a small area of the face only (never the screen's brightness), and
	 * its rate is bounded by the data to at most two a second (BlinkIntervalMin >= 0.5 s), below the limit of three.
	 */
	class CENIZALOGIC_API FFace
	{
	public:
		/** Back to neutral; the first blink is drawn again on the next Step. */
		void Reset();

		/** One fixed step of Dt seconds. Returns the expression for this step. */
		EFaceExpression Step(const FFaceInput& Input, const FFaceParams& Params, FRng& Rng, double Dt = FixedStepSeconds);

		EFaceExpression GetExpression() const { return Expression; }

	private:
		double DrawInterval(const FFaceParams& Params, FRng& Rng) const;

		EFaceExpression Expression = EFaceExpression::Neutral;
		/** Seconds until the next blink starts. */
		double UntilBlink = 0.0;
		/** Seconds the eyes stay closed from now (0 when open). */
		double BlinkLeft = 0.0;
		double EffortLeft = 0.0;
		bool bScheduled = false;
	};
} // namespace Ceniza
