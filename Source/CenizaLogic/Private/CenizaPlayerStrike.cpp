#include "CenizaPlayerStrike.h"

namespace Ceniza
{
	FStrikeSpec MakeStrikeSpec(const FComboStepParams& Step, const FVector2D& Position, double Yaw, int32 SwingId)
	{
		FStrikeSpec Strike;
		Strike.AttackerPos = Position;
		Strike.FacingYaw = Yaw;
		Strike.Range = Step.Range;
		Strike.HalfArc = Step.HalfArc;
		Strike.Damage = Step.Damage;
		Strike.SwingId = SwingId;
		return Strike;
	}

	bool IsStrikeLineClear(const FVector2D& AttackerPos, const FVector2D& TargetPos, double TargetRadius, FIsStrikeBlocked IsBlocked)
	{
		if (!IsBlocked(TargetPos))
		{
			return true;
		}
		const FVector2D Offset = TargetPos - AttackerPos;
		const double Distance = Offset.Size();
		if (!(Distance > UE_DOUBLE_KINDA_SMALL_NUMBER))
		{
			return false;
		}
		const FVector2D Side = FVector2D(-Offset.Y, Offset.X) * (FMath::Max(TargetRadius, 0.0) * StrikeSideShare / Distance);
		return !IsBlocked(TargetPos + Side) || !IsBlocked(TargetPos - Side);
	}

	namespace
	{
		bool NothingBlocks(const FVector2D&)
		{
			return false;
		}

		/** Hits one enemy if it can be hit, is in the strike zone and is not covered. True if it was hurt. */
		bool StrikeOne(
			const FStrikeSpec& Strike, FEnemy& Enemy, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events, FIsStrikeBlocked IsBlocked)
		{
			if (!Enemy.IsHittable() || Enemy.HasTakenSwing(Strike.SwingId) ||
				!IsInStrikeZone(
					Strike.AttackerPos, Strike.FacingYaw, Enemy.GetPosition(), Enemy.GetParams().Radius, Strike.Range, Strike.HalfArc) ||
				!IsStrikeLineClear(Strike.AttackerPos, Enemy.GetPosition(), Enemy.GetParams().Radius, IsBlocked))
			{
				return false;
			}
			return Enemy.ReceiveHit(Strike.SwingId, Strike.Damage, Strike.AttackerPos, Rng, StepIndex, Events, Strike.bCounter) > 0.0;
		}
	} // namespace

	int32 ApplyStrike(const FStrikeSpec& Strike, TArrayView<FEnemy> Enemies, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		int32 Hurt = 0;
		for (FEnemy& Enemy : Enemies)
		{
			Hurt += StrikeOne(Strike, Enemy, Rng, StepIndex, Events, NothingBlocks) ? 1 : 0;
		}
		return Hurt;
	}

	int32 ApplyStrike(const FStrikeSpec& Strike, TConstArrayView<FEnemy*> Enemies, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		return ApplyStrike(Strike, Enemies, Rng, StepIndex, Events, NothingBlocks);
	}

	int32 ApplyStrike(const FStrikeSpec& Strike, TConstArrayView<FEnemy*> Enemies, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events,
		FIsStrikeBlocked IsBlocked)
	{
		int32 Hurt = 0;
		for (FEnemy* Enemy : Enemies)
		{
			Hurt += (Enemy && StrikeOne(Strike, *Enemy, Rng, StepIndex, Events, IsBlocked)) ? 1 : 0;
		}
		return Hurt;
	}

	int32 CutProjectiles(const FStrikeSpec& Strike, FProjectileField& Field, TArray<int32, TInlineAllocator<MaxLiveProjectiles>>& OutCut,
		FIsStrikeBlocked IsBlocked)
	{
		const int32 Before = OutCut.Num();
		for (const FProjectile& Projectile : Field.GetProjectiles())
		{
			if (IsInStrikeZone(
					Strike.AttackerPos, Strike.FacingYaw, Projectile.Position, Projectile.Radius, Strike.Range, Strike.HalfArc) &&
				IsStrikeLineClear(Strike.AttackerPos, Projectile.Position, Projectile.Radius, IsBlocked))
			{
				OutCut.Add(Projectile.Id);
			}
		}
		for (int32 Index = Before; Index < OutCut.Num(); ++Index)
		{
			Field.Remove(OutCut[Index]);
		}
		return OutCut.Num() - Before;
	}
} // namespace Ceniza
