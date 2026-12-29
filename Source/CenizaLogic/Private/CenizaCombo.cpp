#include "CenizaCombo.h"

namespace Ceniza
{
	namespace
	{
		/** Tolerance when comparing times built by adding many 1/60 s steps. */
		constexpr double ComboTimeEpsilon = 1e-9;
	} // namespace

	void FCombo::Reset()
	{
		*this = FCombo();
	}

	void FCombo::Press()
	{
		bHasPress = true;
		PressedAt = Clock;
	}

	const FComboStepParams& FCombo::GetStepParams(const FComboParams& Params) const
	{
		return Params.Steps[FMath::Clamp(StepIndex, 0, ComboStepCount - 1)];
	}

	bool FCombo::HasFreshPress(const FComboParams& Params) const
	{
		return bHasPress && Clock - PressedAt <= Params.InputBuffer + ComboTimeEpsilon;
	}

	bool FCombo::PressChainsFrom(const FComboParams& Params) const
	{
		// A press counts from InputBuffer before the window opens until the swing ends.
		const double WindowStart = StepStartClock + GetStepParams(Params).ChainFrom - Params.InputBuffer;
		return bHasPress && PressedAt >= WindowStart - ComboTimeEpsilon;
	}

	void FCombo::StartStep(int32 Index, double Carry, const FComboParams& Params, int64 Step, TArray<FLogicEvent>& Events)
	{
		Phase = EComboPhase::Attacking;
		StepIndex = Index;
		Time = FMath::Max(Carry, 0.0);
		StepStartClock = Clock - Time;
		++SwingId;
		bHasPress = false;

		FLogicEvent Event;
		Event.Type = ELogicEventType::ComboStepStarted;
		Event.Step = Step;
		Event.Value = static_cast<float>(Index + 1);
		Events.Add(Event);
	}

	void FCombo::Advance(double Dt, const FComboParams& Params, bool bCanAct, int64 Step, TArray<FLogicEvent>& Events)
	{
		bHitWindowOpen = false;
		if (!(Dt > 0.0))
		{
			return;
		}
		Clock += Dt;

		bool bEnteredRecovery = false;
		switch (Phase)
		{
			case EComboPhase::Idle:
				if (bHasPress && !HasFreshPress(Params))
				{
					bHasPress = false;
				}
				if ((bHasPress || bHeld) && bCanAct)
				{
					StartStep(0, 0.0, Params, Step, Events);
				}
				break;

			case EComboPhase::Attacking:
			{
				Time += Dt;
				const double Duration = GetStepParams(Params).Duration;
				if (Time >= Duration - ComboTimeEpsilon)
				{
					const double Carry = Time - Duration;
					if (StepIndex + 1 < ComboStepCount && (bHeld || PressChainsFrom(Params)) && bCanAct)
					{
						StartStep(StepIndex + 1, Carry, Params, Step, Events);
					}
					else
					{
						Phase = EComboPhase::Recovery;
						Time = FMath::Max(Carry, 0.0);
						bEnteredRecovery = true;
					}
				}
				break;
			}

			case EComboPhase::Recovery:
				break;
		}

		if (Phase == EComboPhase::Recovery)
		{
			if (!bEnteredRecovery)
			{
				Time += Dt;
			}
			if (Time >= Params.Recovery - ComboTimeEpsilon)
			{
				const double Carry = Time - Params.Recovery;
				Phase = EComboPhase::Idle;
				Time = 0.0;
				if (bHasPress && !HasFreshPress(Params))
				{
					bHasPress = false;
				}
				if ((bHasPress || bHeld) && bCanAct)
				{
					StartStep(0, Carry, Params, Step, Events);
				}
			}
		}

		if (Phase == EComboPhase::Attacking)
		{
			const FComboStepParams& Swing = GetStepParams(Params);
			bHitWindowOpen = Swing.HitTo > Swing.HitFrom && Time >= Swing.HitFrom && Time - Dt < Swing.HitTo;
		}
	}

	bool FCombo::CanCancelIntoDodge(const FComboParams& Params) const
	{
		if (Phase == EComboPhase::Recovery)
		{
			return true;
		}
		return Phase == EComboPhase::Attacking && Time >= GetStepParams(Params).HitTo;
	}

	void FCombo::CancelForDodge()
	{
		Phase = EComboPhase::Idle;
		Time = 0.0;
		bHasPress = false;
		bHitWindowOpen = false;
	}

	double FCombo::GetLungeSpeed(const FComboParams& Params) const
	{
		if (Phase != EComboPhase::Attacking)
		{
			return 0.0;
		}
		const FComboStepParams& Swing = GetStepParams(Params);
		if (!(Swing.HitTo > 0.0) || Time >= Swing.HitTo)
		{
			return 0.0;
		}
		return Swing.Lunge * (1.0 - Time / Swing.HitTo);
	}
} // namespace Ceniza
