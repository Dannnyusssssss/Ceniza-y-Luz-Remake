#pragma once

#include "CoreMinimal.h"

#include "CenizaLogicEvent.h"

namespace Ceniza
{
	/** Numbers of the practice dummy (Data/Balance.csv, group Dummy). */
	struct FDummyParams
	{
		double MaxHealth = 0.0;
		/** Collision and hit radius, in cm. */
		double Radius = 0.0;
		/** Seconds the dummy stays down before it stands up again with full health. */
		double ResetDelay = 0.0;
	};

	/**
	 * True if a target at TargetPos is inside the strike zone of a swing: its centre is no further than Range plus its radius
	 * from the attacker, and it is inside the cone of half-angle HalfArc around FacingYaw (a target that overlaps the
	 * attacker counts as in front). All on the ground plane: positions in cm, angles in radians. Non-finite input is a miss.
	 */
	CENIZALOGIC_API bool IsInStrikeZone(
		const FVector2D& AttackerPos, double FacingYaw, const FVector2D& TargetPos, double TargetRadius, double Range, double HalfArc);

	/**
	 * A target that takes hits and gets back up: the practice dummy. A swing hurts it once (the swing id says which
	 * swing); at zero health it is down for ResetDelay and then recovers all its health. Time is injected.
	 */
	class CENIZALOGIC_API FDummy
	{
	public:
		/** Full health, standing. TargetId goes into the events. */
		void Reset(const FDummyParams& Params, int32 InTargetId);

		/**
		 * Receives a hit from the swing SwingId. False (nothing changes) if it is down, the damage is not positive, or this swing
		 * already hit it. Reports HitLanded (Value = damage taken) and, if it falls, EntityDefeated.
		 */
		bool ReceiveHit(int32 SwingId, double Damage, int64 Step, TArray<FLogicEvent>& Events);

		/** Advances Dt seconds: a dummy that is down stands up when ResetDelay has passed. */
		void Advance(double Dt, const FDummyParams& Params);

		double GetHealth() const { return Health; }

		bool IsDown() const { return bDown; }

		/** The blow of this swing already landed here: it takes no other. */
		bool HasTakenSwing(int32 SwingId) const { return SwingId == LastSwingId; }

		int32 GetTargetId() const { return TargetId; }

	private:
		double Health = 0.0;
		double DownTime = 0.0;
		int32 TargetId = INDEX_NONE;
		int32 LastSwingId = 0;
		bool bDown = false;
	};
} // namespace Ceniza
