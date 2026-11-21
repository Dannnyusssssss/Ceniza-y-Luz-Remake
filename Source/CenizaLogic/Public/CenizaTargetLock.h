#pragma once

#include "CoreMinimal.h"

#include "CenizaLogicEvent.h"

namespace Ceniza
{
	/** Numbers of the target lock (Data/Balance.csv, group LockOn). Distances in cm, angles in radians. */
	struct FLockParams
	{
		/** A target can be picked from this far... */
		double Range = 0.0;
		/** ...and inside this half-angle around where the player looks (camera or character, the caller chooses). */
		double HalfAngle = 0.0;
		/** A held target is lost beyond this distance. */
		double LoseRange = 0.0;
		/** After switching, wait this long before the next switch. */
		double SwitchCooldown = 0.0;
	};

	/** An enemy the lock can pick. The game layer fills a list of these from its enemies. */
	struct FLockCandidate
	{
		int32 Id = INDEX_NONE;
		FVector2D Position = FVector2D::ZeroVector;
		/** False for those that cannot be targeted (fading, gone, still appearing). */
		bool bTargetable = true;
	};

	/**
	 * Target lock. It only CHOOSES the target and says where the character should face: it never turns the camera (it has no
	 * access to it; the view yaw only comes in as read-only input to pick the target). Picks the nearest targetable enemy within
	 * Range and the cone, switches to the next one to the left or right with a cooldown, and lets go when the target is
	 * gone, cannot be targeted any more or is beyond LoseRange. Time is injected through Update.
	 */
	class CENIZALOGIC_API FTargetLock
	{
	public:
		/** Picks the nearest valid target in front. True and TargetLocked if one was found; a held target is left unchanged otherwise. */
		bool Acquire(const FVector2D& PlayerPos, double ViewYaw, TConstArrayView<FLockCandidate> Candidates, const FLockParams& Params,
			int64 StepIndex, TArray<FLogicEvent>& Events);

		/** Releases the target (TargetLost). False if there was none. */
		bool Release(int64 StepIndex, TArray<FLogicEvent>& Events);

		/** The lock button: releases a held target, else tries to pick one. True if it ends up with a target. */
		bool Toggle(const FVector2D& PlayerPos, double ViewYaw, TConstArrayView<FLockCandidate> Candidates, const FLockParams& Params,
			int64 StepIndex, TArray<FLogicEvent>& Events);

		/**
		 * Moves the lock to the next target on the right (Direction > 0) or on the left (Direction < 0), by the angle around the
		 * player relative to the current target, among those within Range. No wrap-around. False (nothing changes) if there is no
		 * target, the cooldown has not passed or there is none on that side. Reports TargetLost for the old one and TargetLocked.
		 */
		bool Switch(int32 Direction, const FVector2D& PlayerPos, TConstArrayView<FLockCandidate> Candidates, const FLockParams& Params,
			int64 StepIndex, TArray<FLogicEvent>& Events);

		/** Advances Dt seconds (cooldown) and checks the held target: lost if it is gone, not targetable or beyond LoseRange. */
		void Update(double Dt, const FVector2D& PlayerPos, TConstArrayView<FLockCandidate> Candidates, const FLockParams& Params,
			int64 StepIndex, TArray<FLogicEvent>& Events);

		bool HasTarget() const { return TargetId != INDEX_NONE; }

		int32 GetTargetId() const { return TargetId; }

		/** Where the target was at the last Update or pick. */
		const FVector2D& GetTargetPosition() const { return TargetPosition; }

		/** Yaw the character should face to look at the target. False (OutYaw untouched) if there is none or it is on top of the player. */
		bool GetFacingYaw(const FVector2D& PlayerPos, double& OutYaw) const;

		double GetSwitchCooldownLeft() const { return CooldownLeft; }

	private:
		void SetTarget(const FLockCandidate& Candidate, int64 StepIndex, TArray<FLogicEvent>& Events);

		int32 TargetId = INDEX_NONE;
		FVector2D TargetPosition = FVector2D::ZeroVector;
		double CooldownLeft = 0.0;
	};
} // namespace Ceniza
