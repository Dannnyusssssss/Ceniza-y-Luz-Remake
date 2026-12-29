#pragma once

#include "CoreMinimal.h"

#include "CenizaAbility.h"
#include "CenizaCharges.h"
#include "CenizaGeometry.h"
#include "CenizaLogicEvent.h"

namespace Ceniza
{
	/** What a Pulse can reach. */
	enum class EPulseTargetKind : uint8
	{
		Enemy,
		Boss,
		/** A torch of a puzzle. */
		Torch,
		/** A prism of a puzzle. */
		Prism,
		Crystal,
		/** An enemy projectile: the Pulse cuts it and flies on. */
		Projectile,
	};

	/** One thing the Pulse can reach now. The game layer lists only the live ones (not spent torches or fading enemies). */
	struct FPulseTarget
	{
		int32 Id = INDEX_NONE;
		EPulseTargetKind Kind = EPulseTargetKind::Enemy;
		FVector2D Position = FVector2D::ZeroVector;
		double Radius = 0.0;
	};

	/** Where the soft aim sends a Pulse. */
	struct FPulseAim
	{
		double Yaw = 0.0;
		/** Index in the targets of the one it helped toward; INDEX_NONE if the aim was left alone. */
		int32 Target = INDEX_NONE;
	};

	/**
	 * Soft aim help. With a locked target that is in range and in sight, straight at it; else toward the target closest to
	 * ViewYaw inside the cone of AimHalfAngle; else ViewYaw. A target behind a solid is never chosen. Only the direction of the
	 * shot changes: the camera is never touched.
	 */
	CENIZALOGIC_API FPulseAim AimPulse(const FVector2D& From, double ViewYaw, const FVector2D* Locked,
		TConstArrayView<FPulseTarget> Targets, TConstArrayView<FBox2D> Solids, const FPulseParams& Params);

	/** A shot in flight. */
	struct FPulseShot
	{
		/** Negative, so it is never taken for the id of a swing of the Blade. */
		int32 Id = 0;
		FVector2D Position = FVector2D::ZeroVector;
		/** Where it was before the last step, to interpolate the render. */
		FVector2D Previous = FVector2D::ZeroVector;
		FVector2D Direction = FVector2D(1.0, 0.0);
		double Travelled = 0.0;
		/** Seconds since it was fired. */
		double Age = 0.0;
		double Damage = 0.0;
		/** It took a charge of Light when it left. */
		bool bSpent = false;
		/** Projectiles it has cut already, so one that lingers is not reported again. */
		TArray<int32, TInlineAllocator<4>> Cut;
	};

	/** A target reached in a step. */
	struct FPulseHit
	{
		int32 ShotId = 0;
		int32 TargetId = INDEX_NONE;
		EPulseTargetKind Kind = EPulseTargetKind::Enemy;
		FVector2D Position = FVector2D::ZeroVector;
		/** Where the shot came from in this step (to push the target away). */
		FVector2D From = FVector2D::ZeroVector;
		double Damage = 0.0;
		/** The shot took a charge of Light. */
		bool bSpent = false;
	};

	/** How a shot ended in the last Advance (or Stop), for the game to show it. */
	struct FPulseEnd
	{
		int32 ShotId = 0;
		FVector2D Position = FVector2D::ZeroVector;
		/** True if something stopped it (a target or a solid), false if it just ran out of range. */
		bool bStopped = false;
	};

	/** Most shots alive at once. */
	inline constexpr int32 MaxPulseShots = 8;

	/**
	 * The Pulse of Light: its wait and its shots. A shot flies straight over cracks and stops at the first solid, at the first
	 * target or at the end of its range. Time is injected; no allocation while playing.
	 */
	class CENIZALOGIC_API FPulse
	{
	public:
		/**
		 * Fires from From toward Yaw (aim it with AimPulse first). DamageFactor is the temple of the Blade. False, without
		 * spending anything, while waiting or with numbers that are not finite. Reports PulseFired and FlashRequested.
		 *
		 * With Charges, a shot in a fight takes one; with none left nothing is fired and PulseEmpty is reported.
		 */
		bool TryFire(const FVector2D& From, double Yaw, double DamageFactor, const FPulseParams& Params, int64 Step,
			TArray<FLogicEvent>& Events, FPulseCharges* Charges = nullptr);

		/**
		 * Advances Dt seconds: the wait and the shots. Solids are walls, shut gates and solid pieces. Hits are appended to
		 * OutHits (the caller clears it). A hit on an enemy or a boss (also one its armour stops) makes the wait the longer
		 * combat one. Reports PulseEnded and, on a hit, FlashRequested.
		 */
		void Advance(double Dt, const FPulseParams& Params, TConstArrayView<FBox2D> Solids, TConstArrayView<FPulseTarget> Targets,
			int64 Step, TArray<FLogicEvent>& Events, TArray<FPulseHit>& OutHits);

		TConstArrayView<FPulseShot> GetShots() const { return Shots; }

		/** The shots that ended since the last Advance began. */
		TConstArrayView<FPulseEnd> GetEnded() const { return Ended; }

		/**
		 * Stops a shot at Where: something solid that only the game layer knows of (a rock, a column) is in its way. False if
		 * there is no such shot.
		 */
		bool Stop(int32 ShotId, const FVector2D& Where);

		/** For the HUD: fraction left (1 just fired, 0 ready) and seconds left. */
		const FCooldown& GetCooldown() const { return Cooldown; }

		/** Zone change or falling: no shots and ready. */
		void Reset();

	private:
		TArray<FPulseShot, TInlineAllocator<MaxPulseShots>> Shots;
		TArray<FPulseEnd, TInlineAllocator<MaxPulseShots>> Ended;
		FCooldown Cooldown;
		int32 NextId = -1;
	};
} // namespace Ceniza
