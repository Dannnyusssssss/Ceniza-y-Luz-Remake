#include "CenizaCharges.h"

namespace Ceniza
{
	namespace
	{
		/** Tolerance when comparing times built by adding many 1/60 s steps. */
		constexpr double ChargeTimeEpsilon = 1e-9;
	} // namespace

	void FPulseCharges::SetParams(const FChargeParams& InParams)
	{
		// The blows counted stay unless each charge now costs another number of them: the same numbers set again change nothing.
		if (InParams.HitsPerCharge != Params.HitsPerCharge)
		{
			Hits = 0;
		}
		Params = InParams;
		Params.Max = FMath::Max(Params.Max, 0);
		Charges = bFighting ? FMath::Min(Charges, Params.Max) : Params.Max;
		if (Charges >= Params.Max)
		{
			Hits = 0;
		}
	}

	void FPulseCharges::Reset()
	{
		bFighting = false;
		Calm = 0.0;
		LastSwing = 0;
		Refill();
	}

	void FPulseCharges::Refill()
	{
		Charges = Params.Max;
		Hits = 0;
	}

	void FPulseCharges::Advance(double Dt, bool bAlert)
	{
		if (bAlert)
		{
			NotifyFoeStruck();
			return;
		}
		if (!bFighting || !(Dt > 0.0) || !FMath::IsFinite(Dt))
		{
			return;
		}
		Calm += Dt;
		if (Calm >= Params.CalmRefillDelay - ChargeTimeEpsilon)
		{
			bFighting = false;
			Refill();
		}
	}

	void FPulseCharges::NotifyFoeStruck()
	{
		bFighting = true;
		Calm = 0.0;
	}

	void FPulseCharges::NotifyBladeHit(int32 SwingId)
	{
		if (SwingId == LastSwing)
		{
			return;
		}
		LastSwing = SwingId;
		if (Charges >= Params.Max || Params.HitsPerCharge <= 0)
		{
			Hits = 0;
			return;
		}
		if (++Hits >= Params.HitsPerCharge)
		{
			Gain(1);
		}
	}

	void FPulseCharges::Gain(int32 Amount)
	{
		if (Amount <= 0)
		{
			return;
		}
		// A charge from blows starts the count over; so does being full.
		if (Hits >= Params.HitsPerCharge)
		{
			Hits = 0;
		}
		Charges = FMath::Min(Charges + Amount, Params.Max);
		if (Charges >= Params.Max)
		{
			Hits = 0;
		}
	}

	bool FPulseCharges::SpendForShot()
	{
		if (!bFighting || Charges <= 0)
		{
			return false;
		}
		--Charges;
		return true;
	}
} // namespace Ceniza
