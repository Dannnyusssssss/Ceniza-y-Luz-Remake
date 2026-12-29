#include "CenizaGuardianParams.h"

namespace Ceniza
{
	namespace
	{
		constexpr double MaxSeconds = 60.0;
		/** A wide limit for distances, speeds and turn rates: it only keeps nonsense out. */
		constexpr double MaxMeasure = 100000.0;

		struct FRangeCheck
		{
			TArray<FString>& Errors;

			/** Written so that NaN fails. */
			void In(const TCHAR* Field, double Value, double Min, double Max)
			{
				if (!(Value >= Min && Value <= Max))
				{
					Errors.Add(FString::Printf(TEXT("Guardian %s: %g is outside [%g, %g]"), Field, Value, Min, Max));
				}
			}

			void Above0(const TCHAR* Field, double Value)
			{
				if (!(Value > 0.0 && Value <= MaxMeasure))
				{
					Errors.Add(FString::Printf(TEXT("Guardian %s: %g must be above 0"), Field, Value));
				}
			}

			void Timing(const TCHAR* Attack, const FGuardianTiming& Value)
			{
				const FString Name(Attack);
				In(*(Name + TEXT(".windup")), Value.Windup, 0.5, 5.0);
				In(*(Name + TEXT(".active")), Value.Active, 0.05, 3.0);
				In(*(Name + TEXT(".recover")), Value.Recover, 0.1, 5.0);
				In(*(Name + TEXT(".damage")), Value.Damage, 1.0, 16.0);
			}
		};
	} // namespace

	bool ParseGuardianAttack(const FString& Text, EGuardianAttack& Out)
	{
		if (Text == TEXT("sweep"))
		{
			Out = EGuardianAttack::Sweep;
		}
		else if (Text == TEXT("spikes"))
		{
			Out = EGuardianAttack::Spikes;
		}
		else if (Text == TEXT("shards"))
		{
			Out = EGuardianAttack::Shards;
		}
		else
		{
			return false;
		}
		return true;
	}

	const FGuardianTiming& FGuardianParams::TimingOf(EGuardianAttack Attack) const
	{
		switch (Attack)
		{
			case EGuardianAttack::Spikes:
				return Spikes;
			case EGuardianAttack::Shards:
				return Shards;
			default:
				return Sweep;
		}
	}

	bool ValidateGuardian(const FGuardianParams& P, TArray<FString>& OutErrors)
	{
		const int32 Before = OutErrors.Num();
		FRangeCheck Check{OutErrors};
		Check.In(TEXT("maxHealth"), P.MaxHealth, 1.0, 10000.0);
		Check.In(TEXT("radius"), P.Radius, 50.0, 300.0);
		Check.In(TEXT("speed"), P.Speed, 0.0, 1000.0);
		Check.In(TEXT("awaken"), P.Awaken, 0.0, MaxSeconds);
		Check.In(TEXT("stalk"), P.Stalk, 0.0, MaxSeconds);
		Check.In(TEXT("stage2Stalk"), P.Stage2Stalk, 0.0, MaxSeconds);
		Check.In(TEXT("stalkMaxFactor"), P.StalkMaxFactor, 1.0, 10.0);
		Check.Above0(TEXT("stalkTurnRate"), P.StalkTurnRate);
		Check.Above0(TEXT("windupTurnRate"), P.WindupTurnRate);
		Check.In(TEXT("windupTrackShare"), P.WindupTrackShare, 0.0, 1.0);
		Check.Above0(TEXT("sweepApproach"), P.SweepApproach);
		Check.Above0(TEXT("rangedApproach"), P.RangedApproach);
		Check.In(TEXT("farDistance"), P.FarDistance, FMath::Max(P.SweepApproach, P.Sweep.Reach), MaxMeasure);
		if (!(P.FarDistance > P.SweepApproach))
		{
			OutErrors.Add(TEXT("Guardian farDistance must be above sweepApproach"));
		}
		Check.In(TEXT("farSpeed"), P.FarSpeed, P.Speed, 1000.0);
		Check.Above0(TEXT("farStalk"), P.FarStalk);
		Check.In(TEXT("farStalk"), P.FarStalk, 0.0, P.Stalk);
		Check.In(TEXT("farSpikesLead"), P.FarSpikesLead, 0.0, 2.0);
		if (P.Far.IsEmpty() || P.Far.Num() > MaxGuardianPattern || P.Far.Contains(EGuardianAttack::Sweep))
		{
			OutErrors.Add(TEXT("Guardian patterns.far: 1 to 16 attacks, none of them the sweep"));
		}
		Check.In(TEXT("secondStageAt"), P.SecondStageAt, 0.05, 0.95);
		Check.In(TEXT("shielding"), P.Shielding, 0.0, MaxSeconds);
		Check.In(TEXT("stagger"), P.Stagger, 0.0, MaxSeconds);
		Check.In(TEXT("staggerDamageFactor"), P.StaggerDamageFactor, 1.0, 4.0);
		Check.In(TEXT("armorDownTime"), P.ArmorDownTime, 0.0, MaxSeconds);
		Check.In(TEXT("dissolve"), P.Dissolve, 0.0, MaxSeconds);
		Check.In(TEXT("dashHitMargin"), P.DashHitMargin, 0.0, MaxMeasure);
		Check.In(TEXT("leaveMargin"), P.LeaveMargin, 0.0, MaxMeasure);
		Check.In(TEXT("sparksMin"), P.SparksMin, 0.0, 500.0);
		Check.In(TEXT("sparksMax"), P.SparksMax, 0.0, 500.0);
		if (P.SparksMin > P.SparksMax)
		{
			OutErrors.Add(TEXT("Guardian sparksMin is above sparksMax"));
		}
		for (const TArray<EGuardianAttack>* Pattern : {&P.Stage1, &P.Stage2})
		{
			if (Pattern->IsEmpty() || Pattern->Num() > MaxGuardianPattern)
			{
				OutErrors.Add(TEXT("Guardian patterns: 1 to 16 attacks"));
			}
		}
		Check.Timing(TEXT("sweep"), P.Sweep);
		Check.Above0(TEXT("sweep.reach"), P.Sweep.Reach);
		Check.In(TEXT("sweep.halfArc"), P.Sweep.HalfArc, 0.0, UE_DOUBLE_TWO_PI);
		Check.Timing(TEXT("spikes"), P.Spikes);
		Check.Above0(TEXT("spikes.radius"), P.Spikes.Radius);
		Check.In(TEXT("spikes.count"), P.Spikes.Count, 1.0, MaxGuardianCount);
		Check.Above0(TEXT("spikes.spread"), P.Spikes.Spread);
		Check.In(TEXT("spikes.edgeMargin"), P.Spikes.EdgeMargin, 0.0, MaxMeasure);
		Check.Timing(TEXT("shards"), P.Shards);
		Check.In(TEXT("shards.count"), P.Shards.Count, 1.0, MaxGuardianCount);
		Check.In(TEXT("shards.arc"), P.Shards.Arc, 0.0, UE_DOUBLE_TWO_PI);
		Check.Above0(TEXT("shards.speed"), P.Shards.Speed);
		Check.Above0(TEXT("shards.radius"), P.Shards.Radius);
		Check.Above0(TEXT("shards.lifetime"), P.Shards.Lifetime);
		return OutErrors.Num() == Before;
	}

	bool ValidateGuardianEncounter(const FGuardianEncounterParams& P, TArray<FString>& OutErrors)
	{
		const int32 Before = OutErrors.Num();
		FRangeCheck Check{OutErrors};
		Check.In(TEXT("seal.closeX"), P.CloseX, -MaxMeasure, MaxMeasure);
		Check.In(TEXT("summon.secondAt"), P.SecondAt, 0.0, 0.95);
		Check.In(TEXT("summon.healthFactor"), P.HealthFactor, 0.05, 1.0);
		Check.In(TEXT("summon.brumillas"), P.Brumillas, 0.0, MaxGuardianSummons);
		Check.In(TEXT("summon.acechadores"), P.Acechadores, 0.0, MaxGuardianSummons);
		Check.In(TEXT("summon.maxActive"), P.MaxActive, 0.0, MaxGuardianSummons);
		Check.In(TEXT("summon.minPlayerDistance"), P.MinPlayerDistance, 0.0, MaxMeasure);
		return OutErrors.Num() == Before;
	}
} // namespace Ceniza
