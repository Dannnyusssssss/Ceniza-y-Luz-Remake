#include "CenizaProjectile.h"

namespace Ceniza
{
	FProjectileField::FProjectileField()
	{
		Projectiles.Reserve(MaxLiveProjectiles);
	}

	int32 FProjectileField::Spawn(const FProjectileSpawn& Spawn)
	{
		const double Length = Spawn.Direction.Size();
		if (Projectiles.Num() >= MaxLiveProjectiles || !FMath::IsFinite(Length) || !(Length > UE_DOUBLE_SMALL_NUMBER) ||
			!FMath::IsFinite(Spawn.Position.X) || !FMath::IsFinite(Spawn.Position.Y) || !(Spawn.Speed > 0.0) ||
			!FMath::IsFinite(Spawn.Speed) || !(Spawn.Lifetime > 0.0) || !FMath::IsFinite(Spawn.Lifetime) || !(Spawn.Radius >= 0.0) ||
			!FMath::IsFinite(Spawn.Radius))
		{
			return INDEX_NONE;
		}
		FProjectile Projectile;
		Projectile.Id = NextId++;
		Projectile.SourceId = Spawn.SourceId;
		Projectile.Position = Spawn.Position;
		Projectile.Velocity = Spawn.Direction / Length * Spawn.Speed;
		Projectile.Radius = Spawn.Radius;
		Projectile.Damage = Spawn.Damage;
		Projectile.LifeLeft = Spawn.Lifetime;
		Projectile.Attack = Spawn.Attack;
		Projectiles.Add(Projectile);
		return Projectile.Id;
	}

	void FProjectileField::Advance(
		double Dt, const FProjectileTarget& Target, TArray<FProjectileContact>& OutContacts, FDodgedAttacks* OutDodged)
	{
		if (!(Dt > 0.0) || !FMath::IsFinite(Dt))
		{
			return;
		}
		for (int32 Index = Projectiles.Num() - 1; Index >= 0; --Index)
		{
			FProjectile& Projectile = Projectiles[Index];
			Projectile.Position += Projectile.Velocity * Dt;
			Projectile.LifeLeft -= Dt;
			if (Projectile.LifeLeft <= 0.0)
			{
				Projectiles.RemoveAtSwap(Index, EAllowShrinking::No);
				continue;
			}
			const double Reach = Projectile.Radius + FMath::Max(Target.Radius, 0.0);
			const bool bReaches = FVector2D::DistSquared(Projectile.Position, Target.Position) <= Reach * Reach;
			if (bReaches && !Target.bInvulnerable)
			{
				FProjectileContact Contact;
				Contact.ProjectileId = Projectile.Id;
				Contact.SourceId = Projectile.SourceId;
				Contact.Damage = Projectile.Damage;
				Contact.Position = Projectile.Position;
				OutContacts.Add(Contact);
				Projectiles.RemoveAtSwap(Index, EAllowShrinking::No);
			}
			else if (OutDodged && Target.bDodgeWindow &&
					 (bReaches || FVector2D::DistSquared(Projectile.Position, Target.DodgeOrigin) <= Reach * Reach))
			{
				OutDodged->AddUnique(Projectile.Attack);
			}
		}
	}

	bool FProjectileField::Remove(int32 Id)
	{
		for (int32 Index = 0; Index < Projectiles.Num(); ++Index)
		{
			if (Projectiles[Index].Id == Id)
			{
				Projectiles.RemoveAtSwap(Index, EAllowShrinking::No);
				return true;
			}
		}
		return false;
	}

	void FProjectileField::Clear()
	{
		Projectiles.Reset();
	}
} // namespace Ceniza
