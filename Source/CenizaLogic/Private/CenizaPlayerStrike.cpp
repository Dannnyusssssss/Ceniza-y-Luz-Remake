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

	namespace
	{
		/** Hits one enemy if it can be hit and is in the strike zone. True if it was hurt. */
		bool StrikeOne(const FStrikeSpec& Strike, FEnemy& Enemy, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events)
		{
			if (!Enemy.IsHittable() || !IsInStrikeZone(Strike.AttackerPos, Strike.FacingYaw, Enemy.GetPosition(), Enemy.GetParams().Radius,
										   Strike.Range, Strike.HalfArc))
			{
				return false;
			}
			return Enemy.ReceiveHit(Strike.SwingId, Strike.Damage, Strike.AttackerPos, Rng, StepIndex, Events) > 0.0;
		}
	} // namespace

	int32 ApplyStrike(const FStrikeSpec& Strike, TArrayView<FEnemy> Enemies, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		int32 Hurt = 0;
		for (FEnemy& Enemy : Enemies)
		{
			Hurt += StrikeOne(Strike, Enemy, Rng, StepIndex, Events) ? 1 : 0;
		}
		return Hurt;
	}

	int32 ApplyStrike(const FStrikeSpec& Strike, TConstArrayView<FEnemy*> Enemies, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events)
	{
		int32 Hurt = 0;
		for (FEnemy* Enemy : Enemies)
		{
			Hurt += (Enemy && StrikeOne(Strike, *Enemy, Rng, StepIndex, Events)) ? 1 : 0;
		}
		return Hurt;
	}
} // namespace Ceniza
