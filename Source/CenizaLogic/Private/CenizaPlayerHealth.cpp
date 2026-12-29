#include "CenizaPlayerHealth.h"

namespace Ceniza
{
	namespace
	{
		/** Tolerance when counting a time down in steps of 1/60 s. */
		constexpr double GuardTimeEpsilon = 1e-9;

		int32 QuartersFor(int32 Hearts, const FHealthParams& Params)
		{
			return FMath::Max(Hearts, 1) * FMath::Max(Params.QuartersPerHeart, 1);
		}
	} // namespace

	void FPlayerHealth::Reset(const FHealthParams& Params)
	{
		*this = FPlayerHealth();
		MaxQuarters = QuartersFor(FMath::Min(Params.StartHearts, Params.MaxHearts), Params);
		Quarters = MaxQuarters;
	}

	void FPlayerHealth::Restore(const FHealthParams& Params, int32 Hearts, int32 InQuarters)
	{
		*this = FPlayerHealth();
		MaxQuarters = QuartersFor(FMath::Min(Hearts, Params.MaxHearts), Params);
		Quarters = FMath::Clamp(InQuarters, 1, MaxQuarters);
	}

	void FPlayerHealth::Revive()
	{
		Quarters = MaxQuarters;
		InvulnerableTime = 0.0;
		GuardTime = 0.0;
		KnockbackLeft = 0.0;
		DefeatedTime = 0.0;
		bDefeated = false;
	}

	int32 FPlayerHealth::ScaleDamage(double Amount, bool bReducedDamage, const FHealthParams& Params)
	{
		if (!(Amount > 0.0) || !FMath::IsFinite(Amount))
		{
			return 0;
		}
		const int32 Base = FMath::RoundToInt32(Amount);
		if (!bReducedDamage)
		{
			return FMath::Max(Base, 1);
		}
		const double Factor = FMath::IsFinite(Params.ReducedDamageFactor) ? FMath::Clamp(Params.ReducedDamageFactor, 0.0, 1.0) : 1.0;
		return FMath::Max(FMath::CeilToInt32(Base * Factor), 1);
	}

	int32 FPlayerHealth::TakeBlow(
		const FPlayerBlow& Blow, const FHurtContext& Context, const FHealthParams& Params, int64 Step, TArray<FLogicEvent>& Events)
	{
		if (IsInvulnerable(Context.bDodgeInvulnerable))
		{
			return 0;
		}
		const int32 Taken = FMath::Min(Quarters, ScaleDamage(Blow.Quarters, Context.bReducedDamage, Params));
		if (Taken <= 0)
		{
			return 0;
		}
		Quarters -= Taken;
		InvulnerableTime = FMath::Max(Params.InvulnerableAfterHit, 0.0);

		// The push goes away from the blow; from the very same point it goes backwards (-X).
		const FVector2D Away = Context.PlayerPos - Blow.From;
		const double Distance = Away.Size();
		KnockbackDirection = Distance > UE_DOUBLE_SMALL_NUMBER ? Away / Distance : FVector2D(-1.0, 0.0);
		KnockbackLeft = FMath::Max(Params.KnockbackTime, 0.0);

		FLogicEvent Event;
		Event.Type = ELogicEventType::DamageTaken;
		Event.Step = Step;
		Event.SourceId = Blow.SourceId;
		Event.Value = static_cast<float>(Taken);
		Events.Add(Event);

		if (Quarters <= 0)
		{
			Quarters = 0;
			bDefeated = true;
			DefeatedTime = 0.0;
			KnockbackLeft = 0.0;
			Event.Type = ELogicEventType::PlayerDefeated;
			Event.Value = 0.0f;
			Events.Add(Event);
		}
		return Taken;
	}

	int32 FPlayerHealth::Heal(int32 Amount, int64 Step, TArray<FLogicEvent>& Events)
	{
		if (bDefeated || Amount <= 0)
		{
			return 0;
		}
		const int32 Healed = FMath::Min(Amount, MaxQuarters - Quarters);
		if (Healed <= 0)
		{
			return 0;
		}
		Quarters += Healed;
		FLogicEvent Event;
		Event.Type = ELogicEventType::PlayerHealed;
		Event.Step = Step;
		Event.Value = static_cast<float>(Healed);
		Events.Add(Event);
		return Healed;
	}

	bool FPlayerHealth::AddHeart(const FHealthParams& Params, int64 Step, TArray<FLogicEvent>& Events)
	{
		const int32 PerHeart = FMath::Max(Params.QuartersPerHeart, 1);
		if (MaxQuarters / PerHeart >= Params.MaxHearts)
		{
			return false;
		}
		MaxQuarters += PerHeart;
		if (!bDefeated)
		{
			Quarters = FMath::Min(Quarters + PerHeart, MaxQuarters);
		}
		FLogicEvent Event;
		Event.Type = ELogicEventType::HeartAdded;
		Event.Step = Step;
		Event.Value = static_cast<float>(MaxQuarters / PerHeart);
		Events.Add(Event);
		return true;
	}

	void FPlayerHealth::Guard(double Seconds)
	{
		if (!bDefeated && Seconds > 0.0 && FMath::IsFinite(Seconds))
		{
			GuardTime = FMath::Max(GuardTime, Seconds);
		}
	}

	void FPlayerHealth::Advance(double Dt)
	{
		if (!(Dt > 0.0) || !FMath::IsFinite(Dt))
		{
			return;
		}
		InvulnerableTime = FMath::Max(InvulnerableTime - Dt, 0.0);
		KnockbackLeft = FMath::Max(KnockbackLeft - Dt, 0.0);
		GuardTime = GuardTime - Dt <= GuardTimeEpsilon ? 0.0 : GuardTime - Dt;
		if (bDefeated)
		{
			DefeatedTime += Dt;
		}
	}

	FVector2D FPlayerHealth::GetKnockbackVelocity(const FHealthParams& Params) const
	{
		if (!(KnockbackLeft > 0.0) || !(Params.KnockbackTime > 0.0))
		{
			return FVector2D::ZeroVector;
		}
		return KnockbackDirection * (Params.KnockbackSpeed * (KnockbackLeft / Params.KnockbackTime));
	}

	int32 FPlayerHealth::GetHearts(const FHealthParams& Params) const
	{
		const int32 PerHeart = FMath::Max(Params.QuartersPerHeart, 1);
		return (MaxQuarters + PerHeart - 1) / PerHeart;
	}
} // namespace Ceniza
