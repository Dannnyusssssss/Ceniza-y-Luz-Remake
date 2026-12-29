#include "CenizaCombatKit.h"

#include "CenizaGeometry.h"
#include "CenizaPulse.h"

namespace Ceniza
{
	namespace
	{
		/** Tolerance when comparing times built by adding many 1/60 s steps. */
		constexpr double KitTimeEpsilon = 1e-9;
		constexpr double ForgetAttackAfter = 6.0;
	} // namespace

	void FCombatKit::SetParams(const FCombatKitParams& InParams)
	{
		Params = InParams;
		Charges.SetParams(Params.Charges);
	}

	void FCombatKit::Reset()
	{
		Charges.Reset();
		Rewarded = TStaticArray<FRewarded, RememberedAttacks>();
		NextRewarded = 0;
		bDodged = false;
		SinceDodge = 0.0;
		CounterLeft = 0.0;
		CounterSwing = 0;
	}

	void FCombatKit::Advance(double Dt, const FCombatFacts& Facts)
	{
		if (!(Dt > 0.0) || !FMath::IsFinite(Dt))
		{
			return;
		}
		Charges.Advance(Dt, IsCombatAlert(Facts));
		if (bDodged)
		{
			SinceDodge += Dt;
			bDodged = SinceDodge <= Params.PerfectDodge.Window + KitTimeEpsilon;
		}
		CounterLeft = CounterLeft - Dt <= KitTimeEpsilon ? 0.0 : CounterLeft - Dt;
		for (FRewarded& Entry : Rewarded)
		{
			Entry.Age += Dt;
			if (Entry.Age > ForgetAttackAfter)
			{
				Entry = FRewarded();
			}
		}
	}

	void FCombatKit::NotifyPulseHit(const FPulseHit& Hit)
	{
		if (Hit.Kind == EPulseTargetKind::Enemy || Hit.Kind == EPulseTargetKind::Boss)
		{
			Charges.NotifyFoeStruck();
		}
		else if (Hit.bSpent && (Hit.Kind == EPulseTargetKind::Torch || Hit.Kind == EPulseTargetKind::Prism))
		{
			Charges.Refund();
		}
	}

	void FCombatKit::NotifyDodgeStarted(const FVector2D& Origin)
	{
		bDodged = IsFinitePoint(Origin) && Params.PerfectDodge.Window > 0.0;
		DodgeOrigin = Origin;
		SinceDodge = 0.0;
	}

	bool FCombatKit::GetDodgeOrigin(FVector2D& Out) const
	{
		if (bDodged)
		{
			Out = DodgeOrigin;
		}
		return bDodged;
	}

	bool FCombatKit::NotifyAttackDodged(uint64 Key, int64 Step, TArray<FLogicEvent>& Events)
	{
		if (!bDodged || Key == 0)
		{
			return false;
		}
		for (const FRewarded& Entry : Rewarded)
		{
			if (Entry.Key == Key)
			{
				return false;
			}
		}
		Rewarded[NextRewarded] = {Key, 0.0};
		NextRewarded = (NextRewarded + 1) % RememberedAttacks;
		Charges.Gain(Params.Charges.PerfectDodgeGain);
		CounterLeft = Params.Counter.Duration;
		Events.Add({ELogicEventType::PerfectDodge, Step, INDEX_NONE, INDEX_NONE, 0.0f});
		return true;
	}

	double FCombatKit::GetCounterFractionLeft() const
	{
		return Params.Counter.Duration > 0.0 ? FMath::Clamp(CounterLeft / Params.Counter.Duration, 0.0, 1.0) : 0.0;
	}

	void FCombatKit::NotifyBladeHit(int32 SwingId)
	{
		Charges.NotifyBladeHit(SwingId);
		if (CounterLeft > 0.0)
		{
			CounterSwing = SwingId;
			CounterLeft = 0.0;
		}
	}
} // namespace Ceniza
