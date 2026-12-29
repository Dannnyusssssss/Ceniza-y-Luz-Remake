#pragma once

#include "CoreMinimal.h"

#include "CenizaLogicEvent.h"

namespace Ceniza
{
	/** Steps in the Blade of Light combo. */
	inline constexpr int32 ComboStepCount = 3;

	/** Numbers of one swing. They come from Data/Balance.csv (groups Combo1, Combo2, Combo3). Times in seconds. */
	struct FComboStepParams
	{
		/** How long the swing lasts. */
		double Duration = 0.0;
		/** The blade can hurt from HitFrom (inclusive) to HitTo (exclusive), counted from the start of the swing. */
		double HitFrom = 0.0;
		double HitTo = 0.0;
		/** From here to Duration a press chains into the next swing (ChainFrom == Duration: the swing cannot chain). */
		double ChainFrom = 0.0;
		double Damage = 0.0;
		/** Reach from the character's centre, in cm, and half the angle of the cone in front of it, in radians. */
		double Range = 0.0;
		double HalfArc = 0.0;
		/** Forward speed at the start of the swing, in cm/s; it fades to zero by HitTo. */
		double Lunge = 0.0;
	};

	/** The whole combo (Data/Balance.csv, groups Combo1..3 and Combo). */
	struct FComboParams
	{
		FComboStepParams Steps[ComboStepCount];
		/** A press this long before it can be used is remembered (seconds). */
		double InputBuffer = 0.0;
		/** Wait after a swing that did not chain before the next combo can start. */
		double Recovery = 0.0;
	};

	enum class EComboPhase : uint8
	{
		Idle,
		Attacking,
		Recovery,
	};

	/**
	 * State machine of the 3-hit combo: Idle -> Attacking (step 1..3) -> Recovery -> Idle. Advances with the fixed
	 * step. A press inside the input window of a swing (from ChainFrom minus the input buffer until it ends) chains into the
	 * next swing when the current one ends; a press while Idle or in Recovery starts a new combo once possible, if it is
	 * not older than the input buffer. The caller applies the movement (lunge, slowdown) and the damage: this class only
	 * says which swing is on, when its blade can hurt (IsHitWindowOpen) and which swing it is (GetSwingId, to hit a target once).
	 */
	class CENIZALOGIC_API FCombo
	{
	public:
		/** The attack button was pressed now. */
		void Press();

		/**
		 * The attack button is down: the combo goes on by itself at the pace a player tapping in time would keep. It changes
		 * nothing about when a roll may cut a swing.
		 */
		void SetHeld(bool bInHeld) { bHeld = bInHeld; }

		/**
		 * Advances Dt seconds. bCanAct false (the character is rolling, for example) keeps a new swing from starting;
		 * the press waits in the buffer. Reports ComboStepStarted (Value = swing number, 1 to 3).
		 */
		void Advance(double Dt, const FComboParams& Params, bool bCanAct, int64 Step, TArray<FLogicEvent>& Events);

		/** True if a roll may cut the current swing short: after its blade has finished, or during the recovery. */
		bool CanCancelIntoDodge(const FComboParams& Params) const;

		/** Ends the combo at once and forgets the pending press (the roll takes over). */
		void CancelForDodge();

		EComboPhase GetPhase() const { return Phase; }

		bool IsBusy() const { return Phase != EComboPhase::Idle; }

		bool IsAttacking() const { return Phase == EComboPhase::Attacking; }

		/** Current swing, 0 to ComboStepCount - 1 (the last one played while in Recovery). */
		int32 GetStepIndex() const { return StepIndex; }

		/** Counts every swing started since Reset: 0 before the first one. A target hit with this id is not hit again by it. */
		int32 GetSwingId() const { return SwingId; }

		/** Seconds into the current swing. */
		double GetTime() const { return Time; }

		/** True during the logic step in which the blade can hurt. */
		bool IsHitWindowOpen() const { return bHitWindowOpen; }

		/** Parameters of the current swing (the first one if there is none). */
		const FComboStepParams& GetStepParams(const FComboParams& Params) const;

		/** Forward speed of the lunge now, in cm/s (0 when not attacking). */
		double GetLungeSpeed(const FComboParams& Params) const;

		void Reset();

	private:
		void StartStep(int32 Index, double Carry, const FComboParams& Params, int64 Step, TArray<FLogicEvent>& Events);
		bool HasFreshPress(const FComboParams& Params) const;
		bool PressChainsFrom(const FComboParams& Params) const;
		void UpdateHitWindow(double Dt, const FComboParams& Params);

		EComboPhase Phase = EComboPhase::Idle;
		int32 StepIndex = 0;
		int32 SwingId = 0;
		/** Seconds in the current swing, or in the recovery. */
		double Time = 0.0;
		/** Total time advanced; presses and swings are placed on this clock. */
		double Clock = 0.0;
		double StepStartClock = 0.0;
		double PressedAt = 0.0;
		bool bHasPress = false;
		bool bHeld = false;
		bool bHitWindowOpen = false;
	};
} // namespace Ceniza
