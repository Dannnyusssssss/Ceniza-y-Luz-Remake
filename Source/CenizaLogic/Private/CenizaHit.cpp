#include "CenizaHit.h"

#include "CenizaMovement.h"

namespace Ceniza
{
	bool IsInStrikeZone(
		const FVector2D& AttackerPos, double FacingYaw, const FVector2D& TargetPos, double TargetRadius, double Range, double HalfArc)
	{
		if (!FMath::IsFinite(AttackerPos.X) || !FMath::IsFinite(AttackerPos.Y) || !FMath::IsFinite(TargetPos.X) ||
			!FMath::IsFinite(TargetPos.Y) || !FMath::IsFinite(FacingYaw) || !FMath::IsFinite(TargetRadius) || !FMath::IsFinite(Range) ||
			!FMath::IsFinite(HalfArc))
		{
			return false;
		}
		const FVector2D Offset = TargetPos - AttackerPos;
		const double Distance = Offset.Size();
		if (Distance > Range + FMath::Max(TargetRadius, 0.0))
		{
			return false;
		}
		if (Distance <= TargetRadius)
		{
			return true;
		}
		const double AngleToTarget = FMath::Atan2(Offset.Y, Offset.X);
		return FMath::Abs(WrapAngle(AngleToTarget - FacingYaw)) <= HalfArc;
	}

	void FDummy::Reset(const FDummyParams& Params, int32 InTargetId)
	{
		TargetId = InTargetId;
		Health = Params.MaxHealth;
		DownTime = 0.0;
		LastSwingId = 0;
		bDown = false;
	}

	bool FDummy::ReceiveHit(int32 SwingId, double Damage, int64 Step, TArray<FLogicEvent>& Events)
	{
		if (bDown || !(Damage > 0.0) || !FMath::IsFinite(Damage) || SwingId == LastSwingId)
		{
			return false;
		}
		LastSwingId = SwingId;
		const double Taken = FMath::Min(Damage, Health);
		Health -= Taken;

		FLogicEvent Hit;
		Hit.Type = ELogicEventType::HitLanded;
		Hit.Step = Step;
		Hit.TargetId = TargetId;
		Hit.Value = static_cast<float>(Taken);
		Events.Add(Hit);

		if (Health <= 0.0)
		{
			Health = 0.0;
			bDown = true;
			DownTime = 0.0;
			FLogicEvent Defeated = Hit;
			Defeated.Type = ELogicEventType::EntityDefeated;
			Events.Add(Defeated);
		}
		return true;
	}

	void FDummy::Advance(double Dt, const FDummyParams& Params)
	{
		if (!bDown || !(Dt > 0.0))
		{
			return;
		}
		DownTime += Dt;
		if (DownTime >= Params.ResetDelay)
		{
			Reset(Params, TargetId);
		}
	}
} // namespace Ceniza
