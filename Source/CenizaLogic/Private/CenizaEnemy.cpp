#include "CenizaEnemy.h"

#include "CenizaEnemyShared.h"
#include "CenizaGeometry.h"
#include "CenizaMovement.h"

namespace Ceniza
{
	void FEnemy::Spawn(int32 InId, const FEnemyParams& InParams, const FEnemyRules& InRules, const FVector2D& InPosition, double InYaw,
		bool bInRoaming, double HealthFactor)
	{
		*this = FEnemy();
		Params = InParams;
		Rules = InRules;
		Id = InId;
		Position = InPosition;
		Yaw = WrapAngle(InYaw);
		PreviousYaw = Yaw;
		const double Factor = FMath::IsFinite(HealthFactor) && HealthFactor > 0.0 ? HealthFactor : 1.0;
		MaxHealth = FMath::Max(FMath::RoundToDouble(Params.MaxHealth * Factor), 1.0);
		Health = MaxHealth;
		bRoaming = bInRoaming;
		bAlerted = !bInRoaming;
		Phase = bInRoaming ? EEnemyPhase::Idle : EEnemyPhase::Spawning;
		TargetPoint = Position;
	}

	void FEnemy::Vanish()
	{
		if (!IsAlive())
		{
			return;
		}
		Phase = EEnemyPhase::Dying;
		PhaseTime = 0.0;
		PhaseLength = 0.0;
		MoveVelocity = FVector2D::ZeroVector;
		KnockVelocity = FVector2D::ZeroVector;
		bCommitted = false;
		bHasTurn = false;
		bWaiting = false;
		HopSteps = 0;
	}

	bool FEnemy::IsShutOut(const FEnemyContext& Context) const
	{
		return !bSummoned && IsUsableBox(Context.ClosedRoom) && Context.ClosedRoom.IsInsideOrOn(Context.PlayerPos);
	}

	void FEnemy::EmitEvent(ELogicEventType Type, int64 StepIndex, TArray<FLogicEvent>& Events, float Value) const
	{
		FLogicEvent Event;
		Event.Type = Type;
		Event.Step = StepIndex;
		Event.SourceId = Id;
		Event.Value = Value;
		Events.Add(Event);
	}

	void FEnemy::SetPhase(EEnemyPhase NewPhase, double Length, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		Phase = NewPhase;
		PhaseTime = 0.0;
		PhaseLength = Length;
		// Whatever cuts the walk cuts the leap too.
		HopSteps = 0;
		if (NewPhase == EEnemyPhase::Windup)
		{
			EmitEvent(ELogicEventType::EnemyWindupStarted, StepIndex, Events, bWaveAttack ? 1.0f : 0.0f);
		}
		else if (NewPhase == EEnemyPhase::Active)
		{
			bStrikeDone = false;
			++AttackSerial;
			EmitEvent(ELogicEventType::EnemyAttackStarted, StepIndex, Events, bWaveAttack ? 1.0f : 0.0f);
		}
	}

	void FEnemy::FaceToward(const FVector2D& Target, double Dt)
	{
		const FVector2D Offset = Target - Position;
		if (Offset.SizeSquared() <= UE_DOUBLE_SMALL_NUMBER)
		{
			return;
		}
		const double Wanted = FMath::Atan2(Offset.Y, Offset.X);
		const double MaxTurn = Rules.TurnRate * Dt;
		Yaw = WrapAngle(Yaw + FMath::Clamp(WrapAngle(Wanted - Yaw), -MaxTurn, MaxTurn));
	}

	double FEnemy::GetWindupLength() const
	{
		return bWaveAttack ? Rules.Tactics.WaveWindup : Params.Windup;
	}

	double FEnemy::GetRecoverLength() const
	{
		return bWaveAttack ? Rules.Tactics.WaveRecover : Params.Recover;
	}

	double FEnemy::GetWindupProgress() const
	{
		if (Phase != EEnemyPhase::Windup || !(GetWindupLength() > 0.0))
		{
			return 0.0;
		}
		return FMath::Min(PhaseTime / GetWindupLength(), 1.0);
	}

	double FEnemy::GetDissolveProgress() const
	{
		if (Phase == EEnemyPhase::Dead)
		{
			return 1.0;
		}
		if (Phase != EEnemyPhase::Dying)
		{
			return 0.0;
		}
		return Rules.DissolveTime > 0.0 ? FMath::Min(PhaseTime / Rules.DissolveTime, 1.0) : 1.0;
	}

	double FEnemy::ReceiveHit(
		int32 SwingId, double Damage, const FVector2D& From, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events, bool bCounter)
	{
		if (!IsHittable() || SwingId == LastSwingId || !(Damage > 0.0) || !FMath::IsFinite(Damage))
		{
			return 0.0;
		}
		LastSwingId = SwingId;
		const double Dealt = FMath::Min(Health, Damage);
		Health -= Dealt;
		bAlerted = true;

		// The push goes away from the blow; from the very same point it goes backwards from the facing.
		const FVector2D Away = Position - From;
		const double Distance = Away.Size();
		const FVector2D Direction = Distance > UE_DOUBLE_SMALL_NUMBER ? Away / Distance : FVector2D(-FMath::Cos(Yaw), -FMath::Sin(Yaw));
		KnockVelocity = Direction * (Rules.KnockbackSpeed * Params.KnockbackTaken);

		FLogicEvent Hit;
		Hit.Type = ELogicEventType::HitLanded;
		Hit.Step = StepIndex;
		Hit.TargetId = Id;
		Hit.Value = static_cast<float>(Dealt);
		Events.Add(Hit);

		if (Health <= 0.0)
		{
			Health = 0.0;
			MoveVelocity = FVector2D::ZeroVector;
			bCommitted = false;
			SetPhase(EEnemyPhase::Dying, 0.0, StepIndex, Events);
			FLogicEvent Defeated = Hit;
			Defeated.Type = ELogicEventType::EntityDefeated;
			Defeated.Value = 0.0f;
			Events.Add(Defeated);
			// What a boss calls leaves nothing behind: calling it again would be a way to farm.
			if (!bSummoned)
			{
				EmitEvent(ELogicEventType::SparksDropped, StepIndex, Events, static_cast<float>(RollSparkCount(Params, Rng)));
			}
			return Dealt;
		}
		// Whoever can be interrupted is, unless the attack is already under way. A counter-attack interrupts anyone.
		if (bCounter || (Params.bStaggerable && Phase != EEnemyPhase::Active))
		{
			SetPhase(EEnemyPhase::Stagger, Rules.Stagger, StepIndex, Events);
			FLogicEvent Staggered = Hit;
			Staggered.Type = ELogicEventType::EnemyStaggered;
			Events.Add(Staggered);
		}
		return Dealt;
	}

	void FEnemy::Step(double Dt, const FEnemyContext& Context, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events, FEnemyOutput& Out)
	{
		Out = FEnemyOutput();
		if (!(Dt > 0.0) || !FMath::IsFinite(Dt) || Phase == EEnemyPhase::Dead)
		{
			return;
		}
		PreviousYaw = Yaw;
		PhaseTime += Dt;
		MoveVelocity = FVector2D::ZeroVector;
		bCommitted = false;
		bWasWaiting = bWaiting;
		bWaiting = false;
		WaveWait = FMath::Max(WaveWait - Dt, 0.0);
		HopWait = FMath::Max(HopWait - Dt, 0.0);
		if (IsAlive() && !IsAttacking())
		{
			TurnWait += Dt;
			TurnHeld = bHasTurn ? TurnHeld + Dt : 0.0;
			// A turn held for as long as the whole approach takes, with no attack: the others go first.
			if (Params.Speed > 0.0 && TurnHeld > GetEngageDistance() / Params.Speed)
			{
				TurnHeld = 0.0;
				TurnWait = 0.0;
			}
		}

		// The push brakes quickly.
		if (!KnockVelocity.IsZero())
		{
			KnockVelocity *= FMath::Exp(-Rules.KnockbackDamping * Dt);
			if (FMath::Abs(KnockVelocity.X) + FMath::Abs(KnockVelocity.Y) < Rules.KnockbackStopSpeed)
			{
				KnockVelocity = FVector2D::ZeroVector;
			}
		}

		if (Phase == EEnemyPhase::Dying)
		{
			if (EnemyTimeReached(PhaseTime, Rules.DissolveTime))
			{
				Phase = EEnemyPhase::Dead;
				KnockVelocity = FVector2D::ZeroVector;
			}
			return;
		}
		if (Phase == EEnemyPhase::Spawning)
		{
			if (EnemyTimeReached(PhaseTime, Rules.SpawnTime))
			{
				SetPhase(bAlerted ? EEnemyPhase::Chase : EEnemyPhase::Idle, 0.0, StepIndex, Events);
			}
			return;
		}
		if (Phase == EEnemyPhase::Stagger)
		{
			if (EnemyTimeReached(PhaseTime, PhaseLength))
			{
				SetPhase(EEnemyPhase::Chase, 0.0, StepIndex, Events);
			}
			return;
		}

		const FVector2D Offset = Context.PlayerPos - Position;
		const double Distance = Offset.Size();
		const FVector2D ToPlayer = Distance > UE_DOUBLE_SMALL_NUMBER ? Offset / Distance : FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw));

		// With the player down they stand still: an attack already under way ends without harm.
		if (!Context.bPlayerAlive)
		{
			if (Phase == EEnemyPhase::Active || Phase == EEnemyPhase::Recover)
			{
				StepAttack(Dt, Context, Rng, Distance, ToPlayer, false, StepIndex, Events, Out);
			}
			else if (Phase != EEnemyPhase::Idle)
			{
				SetPhase(EEnemyPhase::Idle, 0.0, StepIndex, Events);
			}
			return;
		}

		// The fight with a boss is the player's alone: an attack already under way ends, but no other one starts.
		const bool bInClosedRoom = IsShutOut(Context);
		if (Phase == EEnemyPhase::Idle)
		{
			if (bInClosedRoom)
			{
				return;
			}
			if (bAlerted || Distance <= Params.DetectRange)
			{
				bAlerted = true;
				SetPhase(EEnemyPhase::Chase, 0.0, StepIndex, Events);
			}
			return;
		}
		if (Phase == EEnemyPhase::Windup || Phase == EEnemyPhase::Active || Phase == EEnemyPhase::Recover)
		{
			StepAttack(Dt, Context, Rng, Distance, ToPlayer, true, StepIndex, Events, Out);
			return;
		}

		// A roaming enemy loses sight of a player who walks away and stays where it is. A wounded one looks as far as the
		// player can hurt it from (and the push of that blow).
		double Leash = Params.DetectRange * Rules.LoseInterestFactor;
		if (Health < MaxHealth && Context.PlayerReach > 0.0)
		{
			const double Push = Rules.KnockbackSpeed * Params.KnockbackTaken / Rules.KnockbackDamping;
			Leash = FMath::Max(Leash, Context.PlayerReach + Params.Radius + Push);
		}
		if (bInClosedRoom || (bRoaming && Distance > Leash))
		{
			bAlerted = false;
			SetPhase(EEnemyPhase::Idle, 0.0, StepIndex, Events);
			return;
		}
		StepMovement(Dt, Context, Rng, Distance, ToPlayer, StepIndex, Events);
	}
} // namespace Ceniza
