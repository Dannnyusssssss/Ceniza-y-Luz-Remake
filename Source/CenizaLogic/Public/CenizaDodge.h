#pragma once

#include "CoreMinimal.h"

#include "CenizaLogicEvent.h"

namespace Ceniza
{
	/** Numbers of the dodge roll. They come from Data/Balance.csv (group Dodge). Times in seconds, speeds in cm/s. */
	struct FDodgeParams
	{
		double Duration = 0.0;
		/** Speed at the start of the roll; it brakes down to EndSpeed by the end. */
		double StartSpeed = 0.0;
		double EndSpeed = 0.0;
		/** The player cannot be hurt from InvulnerableFrom (inclusive) to InvulnerableTo (exclusive), counted from the start. */
		double InvulnerableFrom = 0.0;
		double InvulnerableTo = 0.0;
		/** Wait after the roll ends before the next one can start. */
		double Cooldown = 0.0;
	};

	enum class EDodgePhase : uint8
	{
		Ready,
		Dodging,
		Cooldown,
	};

	/**
	 * State machine of the dodge roll: Ready -> Dodging -> Cooldown -> Ready. Advances with the fixed step; the
	 * caller passes the step count so the events it reports carry it. There is no input buffer: the data has no
	 * dodge buffer, so a press while it is not ready is lost (the game layer holds a press only until the next step).
	 */
	class CENIZALOGIC_API FDodge
	{
	public:
		/**
		 * Starts a roll toward Direction (it is normalized). False if not ready or the direction is empty or not finite.
		 * Reports DodgeStarted.
		 */
		bool TryStart(const FVector2D& Direction, int64 Step, TArray<FLogicEvent>& Events);

		/** Advances Dt seconds. Reports DodgeEnded when the roll ends. */
		void Advance(double Dt, const FDodgeParams& Params, int64 Step, TArray<FLogicEvent>& Events);

		EDodgePhase GetPhase() const { return Phase; }

		bool IsDodging() const { return Phase == EDodgePhase::Dodging; }

		/** Unit direction of the current or last roll. */
		const FVector2D& GetDirection() const { return Direction; }

		/** Current roll speed: fast at the start, braking to the end. 0 if not rolling. */
		double GetSpeed(const FDodgeParams& Params) const;

		/** True during the invulnerability window of the roll. */
		bool IsInvulnerable(const FDodgeParams& Params) const;

		/** Progress of the roll in [0, 1] (for animation). 0 if not rolling. */
		double GetProgress(const FDodgeParams& Params) const;

		/** Seconds into the current phase (into the roll while dodging; for the animation to start its clip at the same time). */
		double GetTime() const { return Time; }

		/** Fraction of the normal cooldown (a charm shortens it). Clamped to [0, 1]. */
		void SetCooldownFactor(double Factor);

		double GetCooldownFactor() const { return CooldownFactor; }

		void Reset();

	private:
		EDodgePhase Phase = EDodgePhase::Ready;
		/** Time spent in the current phase. */
		double Time = 0.0;
		FVector2D Direction = FVector2D(1.0, 0.0);
		double CooldownFactor = 1.0;
	};
} // namespace Ceniza
