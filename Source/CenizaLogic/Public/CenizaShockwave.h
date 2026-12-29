#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

#include "CenizaProjectile.h"

namespace Ceniza
{
	/** A stone wave to create (the Brute sends it). Positions in cm, speed in cm/s. */
	struct FShockwaveSpawn
	{
		FVector2D Origin = FVector2D::ZeroVector;
		/** Normalized on creation; it never changes. */
		FVector2D Direction = FVector2D(1.0, 0.0);
		double Speed = 0.0;
		/** How far from Origin it gets. */
		double Range = 0.0;
		/** Half the width of its front. */
		double HalfWidth = 0.0;
		/** Damage to the player, in quarters of heart. */
		double Damage = 0.0;
		int32 SourceId = INDEX_NONE;
		/** Which attack it is (CenizaAttackKey.h). */
		uint64 Attack = 0;
	};

	struct FShockwave
	{
		int32 Id = INDEX_NONE;
		int32 SourceId = INDEX_NONE;
		FVector2D Origin = FVector2D::ZeroVector;
		FVector2D Direction = FVector2D(1.0, 0.0);
		double Speed = 0.0;
		double Range = 0.0;
		double HalfWidth = 0.0;
		double Damage = 0.0;
		/** How far the front has gone. */
		double Travelled = 0.0;
		uint64 Attack = 0;
		/** It already hurt: it goes on, harmless. */
		bool bStruck = false;

		/** The middle of its front. */
		FVector2D GetFront() const { return Origin + Direction * Travelled; }
	};

	/** How a wave ended in the last Advance. */
	struct FShockwaveEnd
	{
		int32 Id = INDEX_NONE;
		FVector2D Position = FVector2D::ZeroVector;
		/** True if a wall stopped it, false if it reached its range. */
		bool bStopped = false;
	};

	/** Most waves alive at once; further spawns are refused. */
	inline constexpr int32 MaxLiveShockwaves = 8;

	/** Asked of the world: true if a wall stands between these two points of the ground Wave runs on. */
	using FIsWayBlocked = TFunctionRef<bool(const FShockwave& Wave, const FVector2D& From, const FVector2D& To)>;

	/**
	 * The stone waves running along the ground: a front of a given width that goes straight until a wall or the end of its range.
	 * It hurts a player it passes over once, unless invulnerable (a roll can cross it), and never through a wall. Time is
	 * injected; no allocation while playing.
	 */
	class CENIZALOGIC_API FShockwaveField
	{
	public:
		/** Creates a wave. Returns its id, or INDEX_NONE if the spawn is invalid or the field is full. */
		int32 Spawn(const FShockwaveSpawn& Spawn);

		/**
		 * Advances Dt seconds. A blow on the player is appended to OutContacts (ProjectileId = the wave, Position = the front
		 * abreast of the player). With the dodge window open and OutDodged, the attacks of the waves that did not hurt but passed
		 * over the player or where the roll started are appended to it.
		 */
		void Advance(double Dt, const FProjectileTarget& Target, FIsWayBlocked IsBlocked, TArray<FProjectileContact>& OutContacts,
			FDodgedAttacks* OutDodged = nullptr);

		void Clear();

		TConstArrayView<FShockwave> GetWaves() const { return Waves; }

		/** The waves that ended in the last Advance. */
		TConstArrayView<FShockwaveEnd> GetEnded() const { return Ended; }

	private:
		TArray<FShockwave, TInlineAllocator<MaxLiveShockwaves>> Waves;
		TArray<FShockwaveEnd, TInlineAllocator<MaxLiveShockwaves>> Ended;
		int32 NextId = 1;
	};
} // namespace Ceniza
