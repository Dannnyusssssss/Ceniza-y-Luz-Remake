#include "CenizaShockwave.h"

#include "CenizaGeometry.h"

namespace Ceniza
{
	namespace
	{
		/**
		 * True if the front, going from From to To (distances from the origin), passes over a circle. OutAbreast: the point of its
		 * middle line beside it.
		 */
		bool PassesOver(const FShockwave& Wave, double From, double To, const FVector2D& Centre, double Radius, FVector2D& OutAbreast)
		{
			const FVector2D Offset = Centre - Wave.Origin;
			const double Along = FVector2D::DotProduct(Offset, Wave.Direction);
			const double Side = FMath::Abs(FVector2D::CrossProduct(Wave.Direction, Offset));
			OutAbreast = Wave.Origin + Wave.Direction * FMath::Clamp(Along, 0.0, To);
			return Along >= 0.0 && Side <= Wave.HalfWidth + Radius && Along + Radius >= From && Along - Radius <= To;
		}
	} // namespace

	int32 FShockwaveField::Spawn(const FShockwaveSpawn& Spawn)
	{
		const double Length = Spawn.Direction.Size();
		if (Waves.Num() >= MaxLiveShockwaves || !IsFinitePoint(Spawn.Origin) || !FMath::IsFinite(Length) ||
			!(Length > UE_DOUBLE_SMALL_NUMBER) || !(Spawn.Speed > 0.0) || !FMath::IsFinite(Spawn.Speed) || !(Spawn.Range > 0.0) ||
			!FMath::IsFinite(Spawn.Range) || !(Spawn.HalfWidth > 0.0) || !FMath::IsFinite(Spawn.HalfWidth))
		{
			return INDEX_NONE;
		}
		FShockwave Wave;
		Wave.Id = NextId++;
		Wave.SourceId = Spawn.SourceId;
		Wave.Origin = Spawn.Origin;
		Wave.Direction = Spawn.Direction / Length;
		Wave.Speed = Spawn.Speed;
		Wave.Range = Spawn.Range;
		Wave.HalfWidth = Spawn.HalfWidth;
		Wave.Damage = Spawn.Damage;
		Wave.Attack = Spawn.Attack;
		Waves.Add(Wave);
		return Wave.Id;
	}

	void FShockwaveField::Advance(double Dt, const FProjectileTarget& Target, FIsWayBlocked IsBlocked,
		TArray<FProjectileContact>& OutContacts, FDodgedAttacks* OutDodged)
	{
		if (!(Dt > 0.0) || !FMath::IsFinite(Dt))
		{
			return;
		}
		Ended.Reset();
		const double Radius = FMath::Max(Target.Radius, 0.0);
		for (int32 Index = Waves.Num() - 1; Index >= 0; --Index)
		{
			FShockwave& Wave = Waves[Index];
			const double Before = Wave.Travelled;
			const double After = FMath::Min(Before + Wave.Speed * Dt, Wave.Range);
			const FVector2D From = Wave.GetFront();
			if (IsBlocked(Wave, From, Wave.Origin + Wave.Direction * After))
			{
				Ended.Add({Wave.Id, From, true});
				Waves.RemoveAt(Index, EAllowShrinking::No);
				continue;
			}
			Wave.Travelled = After;
			if (!Wave.bStruck)
			{
				FVector2D Abreast;
				const bool bReaches =
					PassesOver(Wave, Before, After, Target.Position, Radius, Abreast) && !IsBlocked(Wave, Abreast, Target.Position);
				if (bReaches && !Target.bInvulnerable)
				{
					Wave.bStruck = true;
					OutContacts.Add({Wave.Id, Wave.SourceId, Wave.Damage, Abreast});
				}
				else if (OutDodged && Target.bDodgeWindow &&
						 (bReaches || (PassesOver(Wave, Before, After, Target.DodgeOrigin, Radius, Abreast) &&
										  !IsBlocked(Wave, Abreast, Target.DodgeOrigin))))
				{
					OutDodged->AddUnique(Wave.Attack);
				}
			}
			if (Wave.Travelled >= Wave.Range - UE_DOUBLE_KINDA_SMALL_NUMBER)
			{
				Ended.Add({Wave.Id, Wave.GetFront(), false});
				Waves.RemoveAt(Index, EAllowShrinking::No);
			}
		}
	}

	void FShockwaveField::Clear()
	{
		Waves.Reset();
		Ended.Reset();
	}
} // namespace Ceniza
