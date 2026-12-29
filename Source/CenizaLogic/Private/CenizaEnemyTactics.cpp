#include "CenizaEnemy.h"

#include "CenizaEnemyShared.h"
#include "CenizaFixedStep.h"
#include "CenizaGeometry.h"
#include "CenizaMovement.h"

/* What an enemy does with attack turns, its side of the player, the leap, the stone wave and the front that resists the Pulse. */

namespace Ceniza
{
	namespace
	{
		/** Pacing: every this many seconds it looks at how far it really went... */
		constexpr double PaceWindow = 0.5;
		/** ...and under this share of what it asked for, something is in the way and it turns round. */
		constexpr double PaceBlockedShare = 0.4;
	} // namespace

	float FEnemy::GetTurnTicket(FRng& Rng)
	{
		if (TurnTicket < 0.0f)
		{
			TurnTicket = Rng.NextFloat();
		}
		return TurnTicket;
	}

	double FEnemy::GetEngageDistance() const
	{
		return FMath::Max(Params.AttackRange, Rules.Tactics.WaitDistance) + Rules.CircleEnterMargin;
	}

	bool FEnemy::IsWaveReady(double Distance) const
	{
		const FEnemyTactics& Tactics = Rules.Tactics;
		return Params.Behavior == EEnemyBehavior::Brute && Tactics.WaveRange > 0.0 && Distance > Tactics.WaveMinDistance &&
			   Distance <= Tactics.WaveRange && EnemyTimeReached(FixedStepSeconds, WaveWait);
	}

	bool FEnemy::WantsAttackTurn(const FEnemyContext& Context) const
	{
		if (!bAlerted || !Context.bPlayerAlive || HopSteps > 0 || (Phase != EEnemyPhase::Chase && Phase != EEnemyPhase::Circle) ||
			IsShutOut(Context))
		{
			return false;
		}
		const double Distance = FVector2D::Distance(Position, Context.PlayerPos);
		// The times are looked at as the coming step will see them.
		const double Time = PhaseTime + FixedStepSeconds;
		switch (Params.Behavior)
		{
			case EEnemyBehavior::Charger:
				return Distance <= GetEngageDistance();
			case EEnemyBehavior::Brute:
				return Distance <= GetEngageDistance() || IsWaveReady(Distance);
			case EEnemyBehavior::Circler:
				return Phase == EEnemyPhase::Circle && EnemyTimeReached(Time, PhaseLength) && Distance <= Params.AttackRange;
			case EEnemyBehavior::Shooter:
				return Distance >= Params.PreferredRangeMin && Distance <= Params.PreferredRangeMax && Distance <= Params.AttackRange &&
					   EnemyTimeReached(Time, Rules.ShooterAimDelay);
		}
		return false;
	}

	void FEnemy::Pace(const FVector2D& Velocity)
	{
		MoveVelocity = Velocity;
		// A gap means it was doing something else: start looking again.
		if (PaceTime <= 0.0 || FVector2D::Distance(Position, PaceLast) > Params.Radius)
		{
			PaceTime = 0.0;
			PaceMoved = 0.0;
			PaceAsked = 0.0;
		}
		else
		{
			PaceMoved += FVector2D::Distance(Position, PaceLast);
		}
		PaceLast = Position;
		PaceTime += FixedStepSeconds;
		PaceAsked += Velocity.Size() * FixedStepSeconds;
		if (PaceTime >= PaceWindow)
		{
			if (PaceMoved < PaceAsked * PaceBlockedShare)
			{
				Orbit = -Orbit;
			}
			PaceTime = 0.0;
		}
	}

	void FEnemy::StepWait(double Distance, const FVector2D& ToPlayer, FRng& Rng, double KeepDistance)
	{
		if (!bWasWaiting)
		{
			Orbit = Rng.NextFloat() < 0.5f ? 1 : -1;
			PaceTime = 0.0;
		}
		bWaiting = true;
		const FVector2D Tangent(-ToPlayer.Y * Orbit, ToPlayer.X * Orbit);
		const double Radial = FMath::Clamp((Distance - KeepDistance) / Rules.CircleSmoothing, -1.0, 1.0);
		Pace((Tangent + ToPlayer * Radial).GetSafeNormal() * (Params.Speed * Rules.CircleSpeedFactor));
	}

	void FEnemy::StepFlank(const FEnemyContext& Context, double Distance, const FVector2D& ToPlayer)
	{
		const FEnemyTactics& Tactics = Rules.Tactics;
		const double Speed = Params.Speed * Rules.CircleSpeedFactor;
		// Where it stands and where it is going, as seen by the player from where they look.
		const double Here = WrapAngle(FMath::Atan2(-ToPlayer.Y, -ToPlayer.X) - Context.PlayerYaw);
		const auto Off = [this, &Tactics, Here]()
		{ return WrapAngle(Orbit * (bFlankFar ? Tactics.FlankMaxAngle : Tactics.FlankMinAngle) - Here); };
		double Turn = Off();
		// There: on to the other end of the sector, so it never stands still.
		if (FMath::Abs(Turn) * Distance <= Speed * FixedStepSeconds)
		{
			bFlankFar = !bFlankFar;
			Turn = Off();
		}
		const double Way = Turn >= 0.0 ? 1.0 : -1.0;
		const FVector2D Tangent(ToPlayer.Y * Way, -ToPlayer.X * Way);
		const double Radial = FMath::Clamp((Distance - Params.CircleRadius) / Rules.CircleSmoothing, -1.0, 1.0);
		Pace((Tangent + ToPlayer * Radial) * Speed);
	}

	bool FEnemy::StepHop(
		const FEnemyContext& Context, double Distance, const FVector2D& ToPlayer, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		const FEnemyTactics& Tactics = Rules.Tactics;
		if (HopSteps <= 0)
		{
			if (!(Tactics.HopDistance > 0.0) || !(Distance < Tactics.HopTriggerDistance) || HopWait > 0.0)
			{
				return false;
			}
			const FVector2D To = Position - ToPlayer * Tactics.HopDistance;
			// Only over floor it can walk on, never across a crack nor into a closed room.
			const bool bClear = Context.Ground && Context.Ground->IsHopClear(Id, Position, To) &&
								!IsLineBlocked(Position, To, Context.Cracks, Params.Radius) &&
								(bSummoned || !(IsUsableBox(Context.ClosedRoom) && Context.ClosedRoom.IsInsideOrOn(To)));
			if (!bClear)
			{
				// It looks again shortly, walking away meanwhile.
				HopWait = Tactics.HopDuration;
				return false;
			}
			HopSteps = FMath::Max(FMath::RoundToInt32(Tactics.HopDuration * FixedStepHz), 1);
			HopVelocity = ToPlayer * (-Tactics.HopDistance / (HopSteps * FixedStepSeconds));
			HopWait = Tactics.HopCooldown;
			EmitEvent(ELogicEventType::EnemyHopStarted, StepIndex, Events, 0.0f);
		}
		--HopSteps;
		MoveVelocity = HopVelocity;
		bCommitted = true;
		// It takes aim again once it lands.
		PhaseTime = 0.0;
		return true;
	}

	bool FEnemy::IsFrontal(const FVector2D& From) const
	{
		const FVector2D Toward = From - Position;
		return Toward.SizeSquared() <= UE_DOUBLE_SMALL_NUMBER ||
			   FMath::Abs(WrapAngle(FMath::Atan2(Toward.Y, Toward.X) - Yaw)) <= Rules.Tactics.PulseFrontHalfAngle;
	}

	double FEnemy::ReceivePulse(int32 ShotId, double Damage, const FVector2D& From, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		const bool bResisted = Params.Behavior == EEnemyBehavior::Brute && Rules.Tactics.PulseFrontFactor < 1.0 && IsHittable() &&
							   ShotId != LastSwingId && Damage > 0.0 && FMath::IsFinite(Damage) && IsFrontal(From);
		if (!bResisted)
		{
			return ReceiveHit(ShotId, Damage, From, Rng, StepIndex, Events);
		}
		const double Dealt = ReceiveHit(ShotId, Damage * Rules.Tactics.PulseFrontFactor, From, Rng, StepIndex, Events);
		// Even a front that takes nothing has noticed.
		bAlerted = true;
		FLogicEvent Resisted;
		Resisted.Type = ELogicEventType::PulseResisted;
		Resisted.Step = StepIndex;
		Resisted.TargetId = Id;
		Resisted.Value = static_cast<float>(Dealt);
		Events.Add(Resisted);
		return Dealt;
	}
} // namespace Ceniza
