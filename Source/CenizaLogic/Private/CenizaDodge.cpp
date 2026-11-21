#include "CenizaDodge.h"

namespace Ceniza
{
	namespace
	{
		constexpr double MinDirectionLength = 1e-6;

		void Report(TArray<FLogicEvent>& Events, ELogicEventType Type, int64 Step, double Value)
		{
			FLogicEvent Event;
			Event.Type = Type;
			Event.Step = Step;
			Event.Value = static_cast<float>(Value);
			Events.Add(Event);
		}
	} // namespace

	bool FDodge::TryStart(const FVector2D& InDirection, int64 Step, TArray<FLogicEvent>& Events)
	{
		if (Phase != EDodgePhase::Ready || !FMath::IsFinite(InDirection.X) || !FMath::IsFinite(InDirection.Y))
		{
			return false;
		}
		const double Length = InDirection.Size();
		if (Length < MinDirectionLength)
		{
			return false;
		}
		Phase = EDodgePhase::Dodging;
		Time = 0.0;
		Direction = InDirection / Length;
		Report(Events, ELogicEventType::DodgeStarted, Step, 0.0);
		return true;
	}

	void FDodge::Advance(double Dt, const FDodgeParams& Params, int64 Step, TArray<FLogicEvent>& Events)
	{
		if (Phase == EDodgePhase::Ready || !(Dt > 0.0))
		{
			return;
		}
		Time += Dt;
		if (Phase == EDodgePhase::Dodging && Time >= Params.Duration)
		{
			Phase = EDodgePhase::Cooldown;
			Time -= Params.Duration;
			Report(Events, ELogicEventType::DodgeEnded, Step, 0.0);
		}
		if (Phase == EDodgePhase::Cooldown && Time >= Params.Cooldown * CooldownFactor)
		{
			Phase = EDodgePhase::Ready;
			Time = 0.0;
		}
	}

	double FDodge::GetProgress(const FDodgeParams& Params) const
	{
		if (Phase != EDodgePhase::Dodging || !(Params.Duration > 0.0))
		{
			return 0.0;
		}
		return FMath::Min(Time / Params.Duration, 1.0);
	}

	double FDodge::GetSpeed(const FDodgeParams& Params) const
	{
		if (Phase != EDodgePhase::Dodging)
		{
			return 0.0;
		}
		const double T = GetProgress(Params);
		// Ease-out: the roll starts fast and brakes.
		const double Eased = 1.0 - (1.0 - T) * (1.0 - T);
		return Params.StartSpeed + (Params.EndSpeed - Params.StartSpeed) * Eased;
	}

	bool FDodge::IsInvulnerable(const FDodgeParams& Params) const
	{
		return Phase == EDodgePhase::Dodging && Time >= Params.InvulnerableFrom && Time < Params.InvulnerableTo;
	}

	void FDodge::SetCooldownFactor(double Factor)
	{
		CooldownFactor = FMath::IsFinite(Factor) ? FMath::Clamp(Factor, 0.0, 1.0) : 1.0;
	}

	void FDodge::Reset()
	{
		Phase = EDodgePhase::Ready;
		Time = 0.0;
		Direction = FVector2D(1.0, 0.0);
	}
} // namespace Ceniza
