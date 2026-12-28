#include "CenizaEnemy.h"

#include "CenizaEnemyShared.h"

namespace Ceniza
{
	namespace
	{
		/** Random circling time in [Min, Max). */
		double RollCircleTime(const FEnemyParams& Params, FRng& Rng)
		{
			return Params.CircleTimeMin +
				   static_cast<double>(Rng.NextFloat()) * FMath::Max(Params.CircleTimeMax - Params.CircleTimeMin, 0.0);
		}
	} // namespace

	void FEnemy::StartWindup(const FVector2D& ToPlayer, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		SetPhase(EEnemyPhase::Windup, 0.0, StepIndex, Events);
		MoveVelocity = FVector2D::ZeroVector;
		if (Params.Behavior == EEnemyBehavior::Brute)
		{
			// The slam lands ahead of the Brute, where the player was when the warning began.
			Yaw = FMath::Atan2(ToPlayer.Y, ToPlayer.X);
			TargetPoint = Position + ToPlayer * Params.SlamReach;
		}
	}

	void FEnemy::StepCircle(double Distance, const FVector2D& ToPlayer, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		// Walk around the player (tangent) and correct toward the circling distance.
		const FVector2D Tangent(-ToPlayer.Y * Orbit, ToPlayer.X * Orbit);
		const double Radial = FMath::Clamp((Distance - Params.CircleRadius) / Rules.CircleSmoothing, -1.0, 1.0);
		MoveVelocity = (Tangent + ToPlayer * Radial) * (Params.Speed * Rules.CircleSpeedFactor);
		if (EnemyTimeReached(PhaseTime, PhaseLength) && Distance <= Params.AttackRange)
		{
			StartWindup(ToPlayer, StepIndex, Events);
		}
		else if (Distance > Params.CircleRadius * Rules.CircleBreakFactor)
		{
			SetPhase(EEnemyPhase::Chase, 0.0, StepIndex, Events);
		}
	}

	void FEnemy::StepMovement(double Dt, const FEnemyContext& Context, FRng& Rng, double Distance, const FVector2D& ToPlayer,
		int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		FaceToward(Context.PlayerPos, Dt);
		switch (Params.Behavior)
		{
			case EEnemyBehavior::Charger:
			case EEnemyBehavior::Brute:
				if (Distance <= Params.AttackRange)
				{
					StartWindup(ToPlayer, StepIndex, Events);
				}
				else if (Distance > Params.AttackRange * Rules.ApproachKeepFraction)
				{
					MoveVelocity = ToPlayer * Params.Speed;
				}
				break;

			case EEnemyBehavior::Circler:
				if (Phase == EEnemyPhase::Circle)
				{
					StepCircle(Distance, ToPlayer, StepIndex, Events);
				}
				else if (Distance <= Params.CircleRadius + Rules.CircleEnterMargin)
				{
					Orbit = Rng.NextFloat() < 0.5f ? 1 : -1;
					SetPhase(EEnemyPhase::Circle, RollCircleTime(Params, Rng), StepIndex, Events);
				}
				else
				{
					MoveVelocity = ToPlayer * Params.Speed;
				}
				break;

			case EEnemyBehavior::Shooter:
				if (Distance < Params.PreferredRangeMin)
				{
					MoveVelocity = ToPlayer * -Params.Speed;
				}
				else if (Distance > Params.PreferredRangeMax)
				{
					MoveVelocity = ToPlayer * Params.Speed;
				}
				else if (Distance <= Params.AttackRange && EnemyTimeReached(PhaseTime, Rules.ShooterAimDelay))
				{
					StartWindup(ToPlayer, StepIndex, Events);
				}
				break;
		}
	}

	void FEnemy::StepAttack(double Dt, const FEnemyContext& Context, FRng& Rng, double Distance, const FVector2D& ToPlayer, bool bCanStrike,
		int64 StepIndex, TArray<FLogicEvent>& Events, FEnemyOutput& Out)
	{
		const EEnemyBehavior Behavior = Params.Behavior;
		if (Phase == EEnemyPhase::Windup)
		{
			// During the warning it keeps looking at the player (the Brute already marked where it strikes).
			if (Behavior != EEnemyBehavior::Brute)
			{
				FaceToward(Context.PlayerPos, Dt);
			}
			if (!EnemyTimeReached(PhaseTime, Params.Windup))
			{
				return;
			}
			if (Behavior == EEnemyBehavior::Charger || Behavior == EEnemyBehavior::Circler)
			{
				AttackDirection = ToPlayer;
				Yaw = FMath::Atan2(ToPlayer.Y, ToPlayer.X);
			}
			SetPhase(EEnemyPhase::Active, 0.0, StepIndex, Events);
			if (Behavior == EEnemyBehavior::Shooter && bCanStrike)
			{
				Out.bFireProjectile = true;
				Out.Projectile.Position = Position + ToPlayer * (Params.Radius + Rules.MuzzleGap);
				Out.Projectile.Direction = ToPlayer;
				Out.Projectile.Speed = Params.ProjectileSpeed;
				Out.Projectile.Radius = Params.ProjectileRadius;
				Out.Projectile.Lifetime = Params.ProjectileLifetime;
				Out.Projectile.Damage = Params.Damage;
				Out.Projectile.SourceId = Id;
				bStrikeDone = true;
				EmitEvent(ELogicEventType::ProjectileFired, StepIndex, Events, 0.0f);
			}
			return;
		}

		if (Phase == EEnemyPhase::Active)
		{
			if (Behavior == EEnemyBehavior::Charger || Behavior == EEnemyBehavior::Circler)
			{
				MoveVelocity = AttackDirection * (Behavior == EEnemyBehavior::Charger ? Params.LungeSpeed : Params.DashSpeed);
				bCommitted = true;
			}
			// The blow hurts once it has landed, not from the first frame of the attack.
			if (bCanStrike && !bStrikeDone && Params.HitRadius > 0.0 && EnemyTimeReached(PhaseTime, Params.ImpactDelay))
			{
				const FVector2D HitPoint = Behavior == EEnemyBehavior::Brute ? TargetPoint : Position;
				if (FVector2D::Distance(HitPoint, Context.PlayerPos) <= Params.HitRadius + Context.PlayerRadius)
				{
					Out.bStrike = true;
					Out.Strike.Damage = Params.Damage;
					Out.Strike.From = Position;
				}
			}
			if (EnemyTimeReached(PhaseTime, Params.Active))
			{
				SetPhase(EEnemyPhase::Recover, 0.0, StepIndex, Events);
			}
			return;
		}

		// Recover: the moment to counterattack.
		if (EnemyTimeReached(PhaseTime, Params.Recover))
		{
			if (Behavior == EEnemyBehavior::Circler && Distance <= Params.CircleRadius * Rules.CircleResumeFactor)
			{
				SetPhase(EEnemyPhase::Circle, RollCircleTime(Params, Rng), StepIndex, Events);
			}
			else
			{
				SetPhase(EEnemyPhase::Chase, 0.0, StepIndex, Events);
			}
		}
	}
} // namespace Ceniza
