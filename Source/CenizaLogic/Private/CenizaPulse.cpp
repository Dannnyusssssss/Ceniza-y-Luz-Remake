#include "CenizaPulse.h"

#include "CenizaMovement.h"

namespace Ceniza
{
	namespace
	{
		/** Distance to the first solid within Length; a larger number if the way is clear. */
		double FirstSolid(const FVector2D& From, const FVector2D& Direction, double Length, TConstArrayView<FBox2D> Solids, double Radius)
		{
			double Best = TNumericLimits<double>::Max();
			for (const FBox2D& Box : Solids)
			{
				FRaySpan Span;
				if (RaySpanBox(From, Direction, Box, Radius, Span) && Span.Exit > 0.0 && Span.Enter <= Length)
				{
					Best = FMath::Min(Best, FMath::Max(Span.Enter, 0.0));
				}
			}
			return Best;
		}

		/** Distance along the ray at which a shot touches a target within Length. */
		bool EntersTarget(
			const FVector2D& From, const FVector2D& Direction, const FPulseTarget& Target, double ShotRadius, double Length, double& Out)
		{
			FRaySpan Span;
			if (!RaySpanCircle(From, Direction, Target.Position, Target.Radius + ShotRadius, Span) || Span.Exit <= 0.0 ||
				Span.Enter > Length)
			{
				return false;
			}
			Out = FMath::Max(Span.Enter, 0.0);
			return true;
		}
	} // namespace

	FPulseAim AimPulse(const FVector2D& From, double ViewYaw, const FVector2D* Locked, TConstArrayView<FPulseTarget> Targets,
		TConstArrayView<FBox2D> Solids, const FPulseParams& Params)
	{
		FPulseAim Aim;
		Aim.Yaw = WrapAngle(ViewYaw);
		if (!IsFinitePoint(From))
		{
			return Aim;
		}
		const auto CanSee = [&From, &Solids, &Params](const FVector2D& Where, double& OutYaw)
		{
			const FVector2D Delta = Where - From;
			const double Distance = Delta.Size();
			if (!IsFinitePoint(Where) || !(Distance > 1.0) || Distance > Params.Range || IsLineBlocked(From, Where, Solids))
			{
				return false;
			}
			OutYaw = FMath::Atan2(Delta.Y, Delta.X);
			return true;
		};

		double Yaw = 0.0;
		if (Locked && CanSee(*Locked, Yaw))
		{
			Aim.Yaw = Yaw;
			for (int32 Index = 0; Index < Targets.Num(); ++Index)
			{
				if (Targets[Index].Position.Equals(*Locked, 1.0))
				{
					Aim.Target = Index;
					break;
				}
			}
			return Aim;
		}

		double Best = TNumericLimits<double>::Max();
		for (int32 Index = 0; Index < Targets.Num(); ++Index)
		{
			const FPulseTarget& Target = Targets[Index];
			if (Target.Kind == EPulseTargetKind::Projectile || !CanSee(Target.Position, Yaw))
			{
				continue;
			}
			const double Off = FMath::Abs(WrapAngle(Yaw - ViewYaw));
			if (Off <= Params.AimHalfAngle && Off < Best)
			{
				Best = Off;
				Aim.Yaw = Yaw;
				Aim.Target = Index;
			}
		}
		return Aim;
	}

	bool FPulse::TryFire(const FVector2D& From, double Yaw, double DamageFactor, const FPulseParams& Params, int64 Step,
		TArray<FLogicEvent>& Events, FPulseCharges* Charges)
	{
		if (!IsFinitePoint(From) || !FMath::IsFinite(Yaw) || !(Params.Speed > 0.0) || !(Params.Range > 0.0))
		{
			return false;
		}
		if (Charges && !Charges->CanFire())
		{
			Charges->NotifyDryShot();
			Events.Add({ELogicEventType::PulseEmpty, Step, INDEX_NONE, INDEX_NONE, 0.0f});
			return false;
		}
		if (!Cooldown.IsReady() || Shots.Num() >= MaxPulseShots)
		{
			return false;
		}
		FPulseShot Shot;
		Shot.Id = NextId--;
		Shot.Position = From;
		Shot.Previous = From;
		Shot.Direction = FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw));
		const double Factor = FMath::IsFinite(DamageFactor) && DamageFactor > 0.0 ? DamageFactor : 1.0;
		Shot.Damage = FMath::RoundToDouble(Params.Damage * Factor);
		Shot.bSpent = Charges && Charges->SpendForShot();
		Shots.Add(Shot);
		Cooldown.Start(Params.Cooldown);
		Events.Add({ELogicEventType::PulseFired, Step, Shot.Id, INDEX_NONE, 0.0f});
		Events.Add({ELogicEventType::FlashRequested, Step, Shot.Id, INDEX_NONE, static_cast<float>(EFlashSource::PulseFired)});
		return true;
	}

	void FPulse::Advance(double Dt, const FPulseParams& Params, TConstArrayView<FBox2D> Solids, TConstArrayView<FPulseTarget> Targets,
		int64 Step, TArray<FLogicEvent>& Events, TArray<FPulseHit>& OutHits)
	{
		if (!(Dt > 0.0) || !FMath::IsFinite(Dt))
		{
			return;
		}
		Cooldown.Advance(Dt);
		Ended.Reset();
		for (int32 Index = 0; Index < Shots.Num(); ++Index)
		{
			FPulseShot& Shot = Shots[Index];
			Shot.Age += Dt;
			const double Left = Params.Range - Shot.Travelled;
			const double Length = FMath::Clamp(Params.Speed * Dt, 0.0, FMath::Max(Left, 0.0));
			const FVector2D From = Shot.Position;
			const double Stop = FirstSolid(From, Shot.Direction, Length, Solids, Params.Radius);

			// The first target of the way, if it comes before the solid.
			int32 Reached = INDEX_NONE;
			double ReachedAt = TNumericLimits<double>::Max();
			for (int32 Candidate = 0; Candidate < Targets.Num(); ++Candidate)
			{
				double At = 0.0;
				if (Targets[Candidate].Kind != EPulseTargetKind::Projectile &&
					EntersTarget(From, Shot.Direction, Targets[Candidate], Params.Radius, Length, At) && At <= Stop && At < ReachedAt)
				{
					Reached = Candidate;
					ReachedAt = At;
				}
			}
			const double End = FMath::Min3(Stop, ReachedAt, Length);
			// Enemy projectiles on the way are cut and do not stop it.
			for (const FPulseTarget& Target : Targets)
			{
				double At = 0.0;
				if (Target.Kind == EPulseTargetKind::Projectile && !Shot.Cut.Contains(Target.Id) &&
					EntersTarget(From, Shot.Direction, Target, Params.Radius, Length, At) && At <= End)
				{
					Shot.Cut.Add(Target.Id);
					OutHits.Add({Shot.Id, Target.Id, Target.Kind, From + Shot.Direction * At, From, Shot.Damage, Shot.bSpent});
				}
			}

			Shot.Previous = From;
			Shot.Position = From + Shot.Direction * End;
			Shot.Travelled += End;
			if (Reached != INDEX_NONE)
			{
				const FPulseTarget& Target = Targets[Reached];
				OutHits.Add({Shot.Id, Target.Id, Target.Kind, Shot.Position, From, Shot.Damage, Shot.bSpent});
				Events.Add({ELogicEventType::FlashRequested, Step, Shot.Id, Target.Id, static_cast<float>(EFlashSource::PulseHit)});
				// In a fight it takes longer to come back; puzzles keep their pace.
				if (Target.Kind == EPulseTargetKind::Enemy || Target.Kind == EPulseTargetKind::Boss)
				{
					Cooldown.Stretch(Params.CombatCooldown, Shot.Age);
				}
			}
			if (Reached != INDEX_NONE || Stop <= Length || Shot.Travelled >= Params.Range - UE_DOUBLE_KINDA_SMALL_NUMBER)
			{
				const int32 Target = Reached != INDEX_NONE ? Targets[Reached].Id : INDEX_NONE;
				Events.Add({ELogicEventType::PulseEnded, Step, Shot.Id, Target, 0.0f});
				Ended.Add({Shot.Id, Shot.Position, Reached != INDEX_NONE || Stop <= Length});
				Shots.RemoveAt(Index--, EAllowShrinking::No);
			}
		}
	}

	bool FPulse::Stop(int32 ShotId, const FVector2D& Where)
	{
		const int32 Index = Shots.IndexOfByPredicate([ShotId](const FPulseShot& Shot) { return Shot.Id == ShotId; });
		if (Index == INDEX_NONE)
		{
			return false;
		}
		if (Ended.Num() < MaxPulseShots)
		{
			Ended.Add({ShotId, Where, true});
		}
		Shots.RemoveAt(Index, EAllowShrinking::No);
		return true;
	}

	void FPulse::Reset()
	{
		Shots.Reset();
		Ended.Reset();
		Cooldown.Reset();
	}
} // namespace Ceniza
