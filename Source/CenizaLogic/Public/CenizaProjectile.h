#pragma once

#include "CoreMinimal.h"

#include "CenizaLogicEvent.h"

namespace Ceniza
{
	/** A projectile to create (an enemy fires it). Positions in cm, speed in cm/s, times in seconds. */
	struct FProjectileSpawn
	{
		FVector2D Position = FVector2D::ZeroVector;
		/** Direction of flight; it is normalized and never changes: projectiles do not home in. */
		FVector2D Direction = FVector2D(1.0, 0.0);
		double Speed = 0.0;
		double Radius = 0.0;
		/** Seconds it flies before it fades away. */
		double Lifetime = 0.0;
		/** Damage to the player, in quarters of heart. */
		double Damage = 0.0;
		int32 SourceId = INDEX_NONE;
		/** Which attack it belongs to (CenizaAttackKey.h): a volley shares one. */
		uint64 Attack = 0;
	};

	struct FProjectile
	{
		int32 Id = INDEX_NONE;
		int32 SourceId = INDEX_NONE;
		FVector2D Position = FVector2D::ZeroVector;
		FVector2D Velocity = FVector2D::ZeroVector;
		double Radius = 0.0;
		double Damage = 0.0;
		/** Seconds of flight left. */
		double LifeLeft = 0.0;
		uint64 Attack = 0;
	};

	/** What the player offers to the projectiles in one step. */
	struct FProjectileTarget
	{
		FVector2D Position = FVector2D::ZeroVector;
		double Radius = 0.0;
		/** FPlayerHealth::IsInvulnerable(...): while true the projectiles fly through the player (a roll can cross them). */
		bool bInvulnerable = false;
		/** A roll just started at DodgeOrigin: projectiles that reach the player or that point are reported as dodged. */
		bool bDodgeWindow = false;
		FVector2D DodgeOrigin = FVector2D::ZeroVector;
	};

	/** A projectile that reached the player this step (it is already gone). The game layer turns it into a blow. */
	struct FProjectileContact
	{
		int32 ProjectileId = INDEX_NONE;
		int32 SourceId = INDEX_NONE;
		double Damage = 0.0;
		/** Where it was (the push goes away from here). */
		FVector2D Position = FVector2D::ZeroVector;
	};

	/** Most projectiles alive at once; further spawns are refused (no allocation while playing). */
	inline constexpr int32 MaxLiveProjectiles = 32;

	/** The attacks (CenizaAttackKey.h) a step found dodged. */
	using FDodgedAttacks = TArray<uint64, TInlineAllocator<MaxLiveProjectiles>>;

	/**
	 * The projectiles in flight: straight, slow, with a radius and a life span. Each one moves along a fixed line
	 * (never toward the player), fades when its life is over and is used up when it touches the player, unless the player is
	 * invulnerable (then it flies on). Walls belong to the engine: the game layer calls Remove when one is hit.
	 */
	class CENIZALOGIC_API FProjectileField
	{
	public:
		FProjectileField();

		/** Creates a projectile. Returns its id, or INDEX_NONE if the spawn is invalid or the field is full. */
		int32 Spawn(const FProjectileSpawn& Spawn);

		/**
		 * Advances Dt seconds. Contacts are appended to OutContacts (clear it before; keep its capacity between calls).
		 * Projectiles whose life is over disappear. With the dodge window open and OutDodged, the attacks of those that did not
		 * hurt but would have reached the player or where the roll started are appended to it.
		 */
		void Advance(
			double Dt, const FProjectileTarget& Target, TArray<FProjectileContact>& OutContacts, FDodgedAttacks* OutDodged = nullptr);

		/** Removes a projectile (it hit a wall, for example). False if it does not exist. */
		bool Remove(int32 Id);

		void Clear();

		TConstArrayView<FProjectile> GetProjectiles() const { return Projectiles; }

		int32 Num() const { return Projectiles.Num(); }

	private:
		TArray<FProjectile, TInlineAllocator<MaxLiveProjectiles>> Projectiles;
		int32 NextId = 1;
	};
} // namespace Ceniza
