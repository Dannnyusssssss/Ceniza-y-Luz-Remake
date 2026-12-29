#pragma once

#include "CenizaAbilityTestWorld.h"
#include "CenizaCombatKit.h"
#include "CenizaPulse.h"
#include "CenizaTestFlags.h"

/** Fixed numbers and helpers for the tests of the charges of Light and the perfect dodge. */
namespace CenizaKitTest
{
	using namespace Ceniza;

	inline constexpr double Dt = CenizaAbilityTest::TestDt;

	inline FCombatKitParams KitParams()
	{
		return {{3, 3, 1, 3.0}, {0.2, 0.06}, {2.5, 1.75}};
	}

	inline FCombatKit MakeKit()
	{
		FCombatKit Kit;
		Kit.SetParams(KitParams());
		Kit.Reset();
		return Kit;
	}

	/** Steps with or without something fighting the player. */
	inline void Run(FCombatKit& Kit, int32 Steps, bool bAlert = false)
	{
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			Kit.Advance(Dt, {bAlert, false, false});
		}
	}

	/** A Pulse whose shots leave one wait after another, in a fight or out of it. */
	inline FPulseParams EvenPulse()
	{
		FPulseParams Params = CenizaAbilityTest::PulseNumbers();
		Params.CombatCooldown = Params.Cooldown;
		return Params;
	}

	/** One Pulse along +X from the origin, played until it is gone; its hits reach the kit. True if it left. */
	inline bool FireAt(FCombatKit& Kit, FPulse& Pulse, TConstArrayView<FPulseTarget> Targets, TArray<FLogicEvent>& Events)
	{
		const FPulseParams Params = EvenPulse();
		if (!Pulse.TryFire(FVector2D::ZeroVector, 0.0, 1.0, Params, 0, Events, &Kit.GetMutableCharges()))
		{
			return false;
		}
		TArray<FPulseHit> Hits;
		for (int32 Index = 0; Index < 120; ++Index)
		{
			Pulse.Advance(Dt, Params, {}, Targets, Index, Events, Hits);
		}
		for (const FPulseHit& Hit : Hits)
		{
			Kit.NotifyPulseHit(Hit);
		}
		return true;
	}
} // namespace CenizaKitTest
