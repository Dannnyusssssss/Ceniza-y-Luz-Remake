#include "CenizaTargetLock.h"

#include "CenizaMovement.h"

namespace Ceniza
{
	namespace
	{
		/** Angles closer than this to the current target do not count as "to the side" when switching (radians). */
		constexpr double SwitchAngleEpsilon = 1e-4;

		bool IsFiniteVector(const FVector2D& Vector)
		{
			return FMath::IsFinite(Vector.X) && FMath::IsFinite(Vector.Y);
		}

		const FLockCandidate* FindById(TConstArrayView<FLockCandidate> Candidates, int32 Id)
		{
			for (const FLockCandidate& Candidate : Candidates)
			{
				if (Candidate.Id == Id)
				{
					return &Candidate;
				}
			}
			return nullptr;
		}

		double AngleTo(const FVector2D& From, const FVector2D& To)
		{
			return FMath::Atan2(To.Y - From.Y, To.X - From.X);
		}

		FLogicEvent MakeEvent(ELogicEventType Type, int32 TargetId, int64 StepIndex)
		{
			FLogicEvent Event;
			Event.Type = Type;
			Event.Step = StepIndex;
			Event.TargetId = TargetId;
			return Event;
		}
	} // namespace

	void FTargetLock::SetTarget(const FLockCandidate& Candidate, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		TargetId = Candidate.Id;
		TargetPosition = Candidate.Position;
		Events.Add(MakeEvent(ELogicEventType::TargetLocked, Candidate.Id, StepIndex));
	}

	bool FTargetLock::Acquire(const FVector2D& PlayerPos, double ViewYaw, TConstArrayView<FLockCandidate> Candidates,
		const FLockParams& Params, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		if (!IsFiniteVector(PlayerPos) || !FMath::IsFinite(ViewYaw))
		{
			return false;
		}
		const FLockCandidate* Best = nullptr;
		double BestDistance = 0.0;
		for (const FLockCandidate& Candidate : Candidates)
		{
			if (!Candidate.bTargetable || Candidate.Id == INDEX_NONE || !IsFiniteVector(Candidate.Position))
			{
				continue;
			}
			const double Distance = FVector2D::Distance(PlayerPos, Candidate.Position);
			if (Distance > Params.Range)
			{
				continue;
			}
			// A candidate on top of the player counts as in front.
			if (Distance > UE_DOUBLE_SMALL_NUMBER &&
				FMath::Abs(WrapAngle(AngleTo(PlayerPos, Candidate.Position) - ViewYaw)) > Params.HalfAngle)
			{
				continue;
			}
			if (Best == nullptr || Distance < BestDistance || (Distance == BestDistance && Candidate.Id < Best->Id))
			{
				Best = &Candidate;
				BestDistance = Distance;
			}
		}
		if (Best == nullptr)
		{
			return false;
		}
		if (HasTarget() && Best->Id == TargetId)
		{
			TargetPosition = Best->Position;
			return true;
		}
		if (HasTarget())
		{
			Events.Add(MakeEvent(ELogicEventType::TargetLost, TargetId, StepIndex));
		}
		SetTarget(*Best, StepIndex, Events);
		return true;
	}

	bool FTargetLock::Release(int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		if (!HasTarget())
		{
			return false;
		}
		Events.Add(MakeEvent(ELogicEventType::TargetLost, TargetId, StepIndex));
		TargetId = INDEX_NONE;
		return true;
	}

	bool FTargetLock::Toggle(const FVector2D& PlayerPos, double ViewYaw, TConstArrayView<FLockCandidate> Candidates,
		const FLockParams& Params, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		if (HasTarget())
		{
			Release(StepIndex, Events);
			return false;
		}
		return Acquire(PlayerPos, ViewYaw, Candidates, Params, StepIndex, Events);
	}

	bool FTargetLock::Switch(int32 Direction, const FVector2D& PlayerPos, TConstArrayView<FLockCandidate> Candidates,
		const FLockParams& Params, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		if (!HasTarget() || Direction == 0 || CooldownLeft > 0.0 || !IsFiniteVector(PlayerPos))
		{
			return false;
		}
		const FLockCandidate* Current = FindById(Candidates, TargetId);
		const double CurrentAngle = AngleTo(PlayerPos, Current != nullptr ? Current->Position : TargetPosition);

		// The nearest angle on the asked side wins; at equal angle the closer one.
		const FLockCandidate* Best = nullptr;
		double BestDelta = 0.0;
		double BestDistance = 0.0;
		for (const FLockCandidate& Candidate : Candidates)
		{
			if (!Candidate.bTargetable || Candidate.Id == INDEX_NONE || Candidate.Id == TargetId || !IsFiniteVector(Candidate.Position))
			{
				continue;
			}
			const double Distance = FVector2D::Distance(PlayerPos, Candidate.Position);
			if (Distance > Params.Range)
			{
				continue;
			}
			// Turning toward +Y is to the right (yaw grows to the right), so a positive angle difference is on the right.
			const double Delta = WrapAngle(AngleTo(PlayerPos, Candidate.Position) - CurrentAngle) * (Direction > 0 ? 1.0 : -1.0);
			if (Delta <= SwitchAngleEpsilon)
			{
				continue;
			}
			if (Best == nullptr || Delta < BestDelta - SwitchAngleEpsilon ||
				(FMath::Abs(Delta - BestDelta) <= SwitchAngleEpsilon && Distance < BestDistance))
			{
				Best = &Candidate;
				BestDelta = Delta;
				BestDistance = Distance;
			}
		}
		if (Best == nullptr)
		{
			return false;
		}
		Events.Add(MakeEvent(ELogicEventType::TargetLost, TargetId, StepIndex));
		SetTarget(*Best, StepIndex, Events);
		CooldownLeft = FMath::Max(Params.SwitchCooldown, 0.0);
		return true;
	}

	void FTargetLock::Update(double Dt, const FVector2D& PlayerPos, TConstArrayView<FLockCandidate> Candidates, const FLockParams& Params,
		int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		if (Dt > 0.0 && FMath::IsFinite(Dt))
		{
			CooldownLeft = FMath::Max(CooldownLeft - Dt, 0.0);
		}
		if (!HasTarget())
		{
			return;
		}
		const FLockCandidate* Current = FindById(Candidates, TargetId);
		if (Current == nullptr || !Current->bTargetable || !IsFiniteVector(Current->Position) ||
			FVector2D::Distance(PlayerPos, Current->Position) > Params.LoseRange)
		{
			Release(StepIndex, Events);
			return;
		}
		TargetPosition = Current->Position;
	}

	bool FTargetLock::GetFacingYaw(const FVector2D& PlayerPos, double& OutYaw) const
	{
		if (!HasTarget() || (TargetPosition - PlayerPos).SizeSquared() <= UE_DOUBLE_SMALL_NUMBER)
		{
			return false;
		}
		OutYaw = AngleTo(PlayerPos, TargetPosition);
		return true;
	}
} // namespace Ceniza
