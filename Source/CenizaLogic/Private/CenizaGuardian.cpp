#include "CenizaGuardian.h"

#include "CenizaAbility.h"
#include "CenizaCatalog.h"
#include "CenizaGeometry.h"
#include "CenizaMovement.h"

namespace Ceniza
{
	namespace
	{
		/** True once a span of time is over: the rounding of the steps must not keep it waiting one more. */
		bool IsOver(double Time, double Length)
		{
			return Time >= Length - UE_DOUBLE_KINDA_SMALL_NUMBER;
		}

		/** Closest point of the room a body of Radius fits in (the middle of a side narrower than the body). */
		FVector2D InsideRoom(const FBox2D& Room, const FVector2D& Point, double Radius)
		{
			if (!IsUsableBox(Room))
			{
				return Point;
			}
			FVector2D Out = Point;
			for (int32 Axis = 0; Axis < 2; ++Axis)
			{
				const double Min = Room.Min[Axis] + Radius;
				const double Max = Room.Max[Axis] - Radius;
				Out[Axis] = Min <= Max ? FMath::Clamp(Out[Axis], Min, Max) : (Room.Min[Axis] + Room.Max[Axis]) * 0.5;
			}
			return Out;
		}
	} // namespace

	void FGuardian::Setup(const FGuardianParams& InParams, const FBossRoomDef& InRoom, bool bInDefeated, int32 InId)
	{
		Params = InParams;
		Room = InRoom.Area;
		Home = InRoom.Position;
		HomeYaw = InRoom.Yaw;
		Id = InId;
		Phase = EGuardianPhase::Dormant;
		Reset();
		if (bInDefeated)
		{
			Phase = EGuardianPhase::Defeated;
			Health = 0.0;
		}
	}

	void FGuardian::Reset()
	{
		if (Phase == EGuardianPhase::Dying || Phase == EGuardianPhase::Defeated)
		{
			return;
		}
		Position = Home;
		PreviousPosition = Home;
		Yaw = HomeYaw;
		PreviousYaw = HomeYaw;
		Health = Params.MaxHealth;
		Stage = 1;
		PatternIndex = 0;
		FarIndex = 0;
		TrailNext = 0;
		TrailCount = 0;
		PlayerPace = FVector2D::ZeroVector;
		LastSwing = 0;
		LastShot = 0;
		ArmorDown = 0.0;
		StaggerTime = Params.Stagger;
		bArmored = false;
		bStruck = false;
		Attack = EGuardianAttack::Sweep;
		Spikes.Reset();
		Enter(EGuardianPhase::Dormant);
	}

	void FGuardian::Enter(EGuardianPhase NewPhase)
	{
		Phase = NewPhase;
		Time = 0.0;
	}

	void FGuardian::Emit(ELogicEventType Type, int64 StepIndex, TArray<FLogicEvent>& Events, float Value) const
	{
		Events.Add({Type, StepIndex, Id, Id, Value});
	}

	bool FGuardian::IsHittable() const
	{
		return Phase == EGuardianPhase::Stalk || Phase == EGuardianPhase::Windup || Phase == EGuardianPhase::Strike ||
			   Phase == EGuardianPhase::Recover || Phase == EGuardianPhase::Stagger;
	}

	double FGuardian::GetWindupProgress() const
	{
		if (Phase != EGuardianPhase::Windup)
		{
			return 0.0;
		}
		const double Windup = Params.TimingOf(Attack).Windup;
		return Windup > 0.0 ? FMath::Clamp(Time / Windup, 0.0, 1.0) : 1.0;
	}

	double FGuardian::GetDissolveProgress() const
	{
		if (Phase == EGuardianPhase::Defeated)
		{
			return 1.0;
		}
		if (Phase != EGuardianPhase::Dying)
		{
			return 0.0;
		}
		return Params.Dissolve > 0.0 ? FMath::Clamp(Time / Params.Dissolve, 0.0, 1.0) : 1.0;
	}

	void FGuardian::FaceToward(const FVector2D& Target, double Dt, double Rate)
	{
		const FVector2D Delta = Target - Position;
		if (Delta.IsNearlyZero())
		{
			return;
		}
		const double Turn = WrapAngle(FMath::Atan2(Delta.Y, Delta.X) - Yaw);
		Yaw = WrapAngle(Yaw + FMath::Clamp(Turn, -Rate * Dt, Rate * Dt));
	}

	void FGuardian::Step(double Dt, const FVector2D& PlayerPos, bool bPlayerAlive, int64 StepIndex, TArray<FLogicEvent>& Events,
		FGuardianOutput& Out, const FVector2D* DodgeOrigin)
	{
		Out.Reset();
		if (!(Dt > 0.0) || !FMath::IsFinite(Dt) || !IsFinitePoint(PlayerPos) || Phase == EGuardianPhase::Defeated)
		{
			return;
		}
		PreviousYaw = Yaw;
		PreviousPosition = Position;
		Time += Dt;
		TrackPlayer(Dt, PlayerPos);
		const bool bInside = !IsUsableBox(Room) || Room.IsInsideOrOn(PlayerPos);

		if (Phase == EGuardianPhase::Dormant)
		{
			if (bInside && bPlayerAlive)
			{
				Enter(EGuardianPhase::Awakening);
				Emit(ELogicEventType::BossAwake, StepIndex, Events);
			}
			return;
		}
		if (Phase == EGuardianPhase::Dying)
		{
			if (IsOver(Time, Params.Dissolve))
			{
				Enter(EGuardianPhase::Defeated);
				Emit(ELogicEventType::BossDefeated, StepIndex, Events);
			}
			return;
		}
		// Leaving the room sends it back: it cannot be worn down from outside or by going in and out. A step or a push over the
		// threshold is not leaving yet.
		if (!bInside && bPlayerAlive && !Room.ExpandBy(Params.LeaveMargin).IsInsideOrOn(PlayerPos))
		{
			Reset();
			Emit(ELogicEventType::BossReset, StepIndex, Events);
			return;
		}

		// The armour comes back with time, though not in the middle of a stagger.
		if (Stage == 2 && !bArmored && Phase != EGuardianPhase::Stagger)
		{
			ArmorDown = FMath::Max(ArmorDown - Dt, 0.0);
			if (ArmorDown <= UE_DOUBLE_KINDA_SMALL_NUMBER)
			{
				bArmored = true;
				Emit(ELogicEventType::BossArmorBack, StepIndex, Events);
			}
		}

		switch (Phase)
		{
			case EGuardianPhase::Awakening:
				if (IsOver(Time, Params.Awaken))
				{
					Enter(EGuardianPhase::Stalk);
				}
				break;
			case EGuardianPhase::Shielding:
				if (IsOver(Time, Params.Shielding))
				{
					Enter(EGuardianPhase::Stalk);
				}
				break;
			case EGuardianPhase::Stagger:
				if (IsOver(Time, StaggerTime))
				{
					Enter(EGuardianPhase::Stalk);
				}
				break;
			case EGuardianPhase::Stalk:
				if (bPlayerAlive)
				{
					StepStalk(Dt, PlayerPos, StepIndex, Events);
				}
				break;
			case EGuardianPhase::Windup:
			{
				const double Windup = Params.TimingOf(Attack).Windup;
				// It stops turning near the end: that last moment is the window to dodge.
				if (Time < Windup * Params.WindupTrackShare)
				{
					FaceToward(PlayerPos, Dt, Params.WindupTurnRate);
				}
				if (IsOver(Time, Windup))
				{
					Enter(EGuardianPhase::Strike);
					Emit(ELogicEventType::BossAttack, StepIndex, Events, static_cast<float>(Attack));
					Emit(ELogicEventType::FlashRequested, StepIndex, Events, static_cast<float>(EFlashSource::BossStrike));
				}
				break;
			}
			case EGuardianPhase::Strike:
				StepStrike(PlayerPos, DodgeOrigin, bPlayerAlive, StepIndex, Events, Out);
				break;
			case EGuardianPhase::Recover:
				if (IsOver(Time, Params.TimingOf(Attack).Recover))
				{
					Spikes.Reset();
					Enter(EGuardianPhase::Stalk);
				}
				break;
			default:
				break;
		}
	}

	void FGuardian::TrackPlayer(double Dt, const FVector2D& PlayerPos)
	{
		PlayerPace = FVector2D::ZeroVector;
		if (TrailCount == GuardianPaceSteps)
		{
			const FVector2D Pace = (PlayerPos - Trail[TrailNext]) / (GuardianPaceSteps * Dt);
			if (Pace.SizeSquared() <= FMath::Square(MaxGuardianLeadSpeed))
			{
				PlayerPace = Pace;
			}
		}
		Trail[TrailNext] = PlayerPos;
		TrailNext = (TrailNext + 1) % GuardianPaceSteps;
		TrailCount = FMath::Min(TrailCount + 1, GuardianPaceSteps);
	}

	bool FGuardian::IsFar(double Distance) const
	{
		return Params.FarDistance > 0.0 && !Params.Far.IsEmpty() && Distance > Params.FarDistance;
	}

	EGuardianAttack FGuardian::NextAttack() const
	{
		const TArray<EGuardianAttack>& List = Pattern();
		return List.IsEmpty() ? EGuardianAttack::Sweep : List[PatternIndex % List.Num()];
	}

	void FGuardian::StepStalk(double Dt, const FVector2D& PlayerPos, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		FaceToward(PlayerPos, Dt, Params.StalkTurnRate);
		const double Wanted = NextAttack() == EGuardianAttack::Sweep ? Params.SweepApproach : Params.RangedApproach;
		double Distance = FVector2D::Distance(PlayerPos, Position);
		if (Distance > Wanted)
		{
			const double Speed = IsFar(Distance) ? Params.FarSpeed : Params.Speed;
			Position = InsideRoom(Room, Position + (PlayerPos - Position) / Distance * (Speed * Dt), Params.Radius);
			Distance = FVector2D::Distance(PlayerPos, Position);
		}
		// Far away it does not wait to get there: it answers at range.
		if (IsFar(Distance))
		{
			if (IsOver(Time, Params.FarStalk))
			{
				StartAttack(true, PlayerPos, StepIndex, Events);
			}
			return;
		}
		const double Pause = Stage == 1 ? Params.Stalk : Params.Stage2Stalk;
		if (IsOver(Time, Pause) && (Distance <= Wanted || IsOver(Time, Pause * Params.StalkMaxFactor)))
		{
			StartAttack(false, PlayerPos, StepIndex, Events);
		}
	}

	void FGuardian::StartAttack(bool bFromAfar, const FVector2D& PlayerPos, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		if (bFromAfar)
		{
			Attack = Params.Far[FarIndex % Params.Far.Num()];
			++FarIndex;
		}
		else
		{
			Attack = NextAttack();
			++PatternIndex;
		}
		bStruck = false;
		++AttackSerial;
		Spikes.Reset();
		if (Attack == EGuardianAttack::Spikes)
		{
			// One where the player is (from afar, where it is heading) and the rest around, all inside the room.
			const int32 Count = FMath::Clamp(Params.Spikes.Count, 1, MaxGuardianCount);
			const FVector2D Centre =
				bFromAfar ? InsideRoom(Room, PlayerPos + PlayerPace * Params.FarSpikesLead, Params.Spikes.EdgeMargin) : PlayerPos;
			Spikes.Add(Centre);
			for (int32 Index = 1; Index < Count; ++Index)
			{
				const double Angle = static_cast<double>(Index) / (Count - 1) * UE_DOUBLE_TWO_PI + 0.6;
				const FVector2D Around = Centre + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Params.Spikes.Spread;
				Spikes.Add(InsideRoom(Room, Around, Params.Spikes.EdgeMargin));
			}
		}
		Enter(EGuardianPhase::Windup);
		Emit(ELogicEventType::BossWindup, StepIndex, Events, static_cast<float>(Attack));
	}

	void FGuardian::StepStrike(const FVector2D& PlayerPos, const FVector2D* DodgeOrigin, bool bPlayerAlive, int64 StepIndex,
		TArray<FLogicEvent>& Events, FGuardianOutput& Out)
	{
		if (!bStruck && Attack == EGuardianAttack::Shards)
		{
			bStruck = true;
			ThrowShards(Out);
			Emit(ELogicEventType::ProjectileFired, StepIndex, Events);
		}
		else if (!bStruck && bPlayerAlive)
		{
			if (ResolveStrike(PlayerPos, Out.Strike))
			{
				bStruck = true;
				Out.bStrike = true;
			}
			else
			{
				Out.bNearMiss = DodgeOrigin && ResolveStrike(*DodgeOrigin, Out.Strike);
			}
			Out.Strike.Attack = MakeAttackKey(Id, AttackSerial);
		}
		if (IsOver(Time, Params.TimingOf(Attack).Active))
		{
			Enter(EGuardianPhase::Recover);
		}
	}

	bool FGuardian::ResolveStrike(const FVector2D& PlayerPos, FEnemyStrike& Out) const
	{
		if (Attack == EGuardianAttack::Sweep)
		{
			const FVector2D Delta = PlayerPos - Position;
			if (Delta.Size() > Params.Sweep.Reach || FMath::Abs(WrapAngle(FMath::Atan2(Delta.Y, Delta.X) - Yaw)) > Params.Sweep.HalfArc)
			{
				return false;
			}
			Out = {Params.Sweep.Damage, Position};
			return true;
		}
		for (const FVector2D& Spike : Spikes)
		{
			if (FVector2D::Distance(PlayerPos, Spike) <= Params.Spikes.Radius)
			{
				Out = {Params.Spikes.Damage, Spike};
				return true;
			}
		}
		return false;
	}

	void FGuardian::ThrowShards(FGuardianOutput& Out) const
	{
		const FGuardianShards& Shards = Params.Shards;
		const int32 Count = FMath::Clamp(Shards.Count, 1, MaxGuardianCount);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const double Angle = Count > 1 ? Yaw + (static_cast<double>(Index) / (Count - 1) - 0.5) * Shards.Arc : Yaw;
			FProjectileSpawn Spawn;
			Spawn.Direction = FVector2D(FMath::Cos(Angle), FMath::Sin(Angle));
			Spawn.Position = Position + Spawn.Direction * Params.Radius;
			Spawn.Speed = Shards.Speed;
			Spawn.Radius = Shards.Radius;
			Spawn.Lifetime = Shards.Lifetime;
			Spawn.Damage = Shards.Damage;
			Spawn.SourceId = Id;
			Spawn.Attack = MakeAttackKey(Id, AttackSerial);
			Out.Projectiles.Add(Spawn);
		}
	}

	double FGuardian::ReceiveHit(int32 HitId, double Damage, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		int32& Last = HitId < 0 ? LastShot : LastSwing;
		if (!IsHittable() || HitId == Last || !(Damage > 0.0) || !FMath::IsFinite(Damage))
		{
			return 0.0;
		}
		Last = HitId;
		if (bArmored)
		{
			Emit(ELogicEventType::BossBlocked, StepIndex, Events);
			return 0.0;
		}
		const double Factor = Phase == EGuardianPhase::Stagger ? Params.StaggerDamageFactor : 1.0;
		const double Dealt = FMath::Min(FMath::RoundToDouble(Damage * Factor), Health);
		Health -= Dealt;
		Emit(ELogicEventType::HitLanded, StepIndex, Events, static_cast<float>(Dealt));
		if (Health <= 0.0)
		{
			Enter(EGuardianPhase::Dying);
			Spikes.Reset();
			Emit(ELogicEventType::EntityDefeated, StepIndex, Events);
			Emit(ELogicEventType::SparksDropped, StepIndex, Events, static_cast<float>(Rng.NextInt(Params.SparksMin, Params.SparksMax)));
			Emit(ELogicEventType::FlashRequested, StepIndex, Events, static_cast<float>(EFlashSource::BossDefeated));
		}
		else if (Stage == 1 && Health <= Params.MaxHealth * Params.SecondStageAt)
		{
			Stage = 2;
			bArmored = true;
			PatternIndex = 0;
			FarIndex = 0;
			Spikes.Reset();
			Enter(EGuardianPhase::Shielding);
			Emit(ELogicEventType::BossStage, StepIndex, Events, 2.0f);
			Emit(ELogicEventType::FlashRequested, StepIndex, Events, static_cast<float>(EFlashSource::BossStage));
		}
		return Dealt;
	}

	bool FGuardian::NotifyDash(
		const FVector2D& From, const FVector2D& To, int64 StepIndex, TArray<FLogicEvent>& Events, const FGuardianBreakBonus& Bonus)
	{
		if (!bArmored || !IsHittable() || !IsFinitePoint(From) || !IsFinitePoint(To) ||
			DistanceToSegment(Position, From, To) > Params.Radius + Params.DashHitMargin)
		{
			return false;
		}
		bArmored = false;
		ArmorDown = Params.ArmorDownTime + FMath::Max(Bonus.ArmorDown, 0.0);
		StaggerTime = Params.Stagger + FMath::Max(Bonus.Stagger, 0.0);
		Spikes.Reset();
		Enter(EGuardianPhase::Stagger);
		Emit(ELogicEventType::BossArmorBroken, StepIndex, Events);
		Emit(ELogicEventType::FlashRequested, StepIndex, Events, static_cast<float>(EFlashSource::BossArmorBroken));
		return true;
	}
} // namespace Ceniza
