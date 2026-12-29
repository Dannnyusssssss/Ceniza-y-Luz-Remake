#include "CenizaEnemyParams.h"

namespace Ceniza
{
	namespace
	{
		bool Positive(double Value)
		{
			return FMath::IsFinite(Value) && Value > 0.0;
		}

		bool NotNegative(double Value)
		{
			return FMath::IsFinite(Value) && Value >= 0.0;
		}
	} // namespace

	bool TryParseEnemyBehavior(const FString& Text, EEnemyBehavior& OutBehavior)
	{
		const FString Clean = Text.TrimStartAndEnd();
		if (Clean.Equals(TEXT("Charger"), ESearchCase::IgnoreCase))
		{
			OutBehavior = EEnemyBehavior::Charger;
		}
		else if (Clean.Equals(TEXT("Circler"), ESearchCase::IgnoreCase))
		{
			OutBehavior = EEnemyBehavior::Circler;
		}
		else if (Clean.Equals(TEXT("Brute"), ESearchCase::IgnoreCase))
		{
			OutBehavior = EEnemyBehavior::Brute;
		}
		else if (Clean.Equals(TEXT("Shooter"), ESearchCase::IgnoreCase))
		{
			OutBehavior = EEnemyBehavior::Shooter;
		}
		else
		{
			return false;
		}
		return true;
	}

	bool IsEnemyParamsValid(const FEnemyParams& P)
	{
		const bool bCommon = Positive(P.MaxHealth) && Positive(P.Radius) && Positive(P.Speed) && Positive(P.DetectRange) &&
							 Positive(P.AttackRange) && Positive(P.Windup) && Positive(P.Active) && NotNegative(P.ImpactDelay) &&
							 P.ImpactDelay < P.Active && NotNegative(P.Recover) && NotNegative(P.Damage) && NotNegative(P.HitRadius) &&
							 NotNegative(P.KnockbackTaken) && P.SparksMin >= 0 && P.SparksMax >= P.SparksMin;
		if (!bCommon)
		{
			return false;
		}
		switch (P.Behavior)
		{
			case EEnemyBehavior::Charger:
				return Positive(P.LungeSpeed);
			case EEnemyBehavior::Circler:
				return Positive(P.CircleRadius) && Positive(P.DashSpeed) && NotNegative(P.CircleTimeMin) &&
					   P.CircleTimeMax >= P.CircleTimeMin && FMath::IsFinite(P.CircleTimeMax);
			case EEnemyBehavior::Brute:
				return Positive(P.SlamReach);
			case EEnemyBehavior::Shooter:
				return NotNegative(P.PreferredRangeMin) && FMath::IsFinite(P.PreferredRangeMax) &&
					   P.PreferredRangeMax >= P.PreferredRangeMin && Positive(P.ProjectileSpeed) && Positive(P.ProjectileRadius) &&
					   Positive(P.ProjectileLifetime);
		}
		return false;
	}

	bool IsEnemyRulesValid(const FEnemyRules& R)
	{
		return NotNegative(R.Stagger) && NotNegative(R.KnockbackSpeed) && Positive(R.KnockbackDamping) && NotNegative(R.DissolveTime) &&
			   NotNegative(R.SpawnTime) && FMath::IsFinite(R.LoseInterestFactor) && R.LoseInterestFactor >= 1.0 && Positive(R.TurnRate) &&
			   Positive(R.ApproachKeepFraction) && R.ApproachKeepFraction <= 1.0 && Positive(R.CircleSpeedFactor) &&
			   NotNegative(R.CircleEnterMargin) && Positive(R.CircleSmoothing) && Positive(R.CircleBreakFactor) &&
			   Positive(R.CircleResumeFactor) && NotNegative(R.ShooterAimDelay) && NotNegative(R.KnockbackStopSpeed) &&
			   NotNegative(R.MuzzleGap) && Positive(R.ReducedFadeShare) && R.ReducedFadeShare <= 1.0;
	}

	bool IsEnemyTacticsValid(const FEnemyTactics& T)
	{
		const bool bTurns =
			T.MaxAttackers >= 1 && T.MaxHeavyAttackers >= 1 && T.MaxHeavyAttackers <= T.MaxAttackers && Positive(T.WaitDistance);
		const bool bFront = NotNegative(T.PulseFrontFactor) && T.PulseFrontFactor <= 1.0 && NotNegative(T.PulseFrontHalfAngle) &&
							T.PulseFrontHalfAngle <= UE_DOUBLE_PI;
		const bool bWave =
			T.WaveRange == 0.0 || (Positive(T.WaveRange) && NotNegative(T.WaveMinDistance) && T.WaveMinDistance < T.WaveRange &&
									  Positive(T.WaveCooldown) && Positive(T.WaveWindup) && NotNegative(T.WaveRecover) &&
									  Positive(T.WaveSpeed) && Positive(T.WaveHalfWidth) && NotNegative(T.WaveDamage));
		const bool bFlank = T.FlankMaxAngle == 0.0 || (NotNegative(T.FlankMinAngle) && T.FlankMinAngle <= T.FlankMaxAngle &&
														  FMath::IsFinite(T.FlankMaxAngle) && T.FlankMaxAngle <= UE_DOUBLE_PI);
		const bool bHop = T.HopDistance == 0.0 || (Positive(T.HopDistance) && Positive(T.HopTriggerDistance) && Positive(T.HopDuration) &&
													  NotNegative(T.HopCooldown));
		return bTurns && bFront && bWave && bFlank && bHop;
	}

	int32 RollSparkCount(const FEnemyParams& Params, FRng& Rng)
	{
		const int32 Min = FMath::Max(Params.SparksMin, 0);
		return Rng.NextInt(Min, Params.SparksMax);
	}
} // namespace Ceniza
