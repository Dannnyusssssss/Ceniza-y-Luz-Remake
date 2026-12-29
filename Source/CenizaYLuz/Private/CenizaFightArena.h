#pragma once

#include "CenizaFightSim.h"

#include "CenizaAttackTurns.h"
#include "CenizaFixedStep.h"
#include "CenizaGuardian.h"
#include "CenizaHit.h"
#include "CenizaShockwave.h"

#if WITH_DEV_AUTOMATION_TESTS

/** What the two simulated fights share: the enemies, what flies and what the swing and the Pulses reach. */
namespace CenizaFightSim
{
	using namespace Ceniza;

	inline constexpr double Dt = Ceniza::FixedStepSeconds;
	inline constexpr int32 CapSteps = 36000;
	/** A warning closer than this stops a countering player; this close, it rolls. */
	inline constexpr double Caution = 0.45;
	inline constexpr double Lead = 0.05;
	inline constexpr double ProjectileLead = 0.08;
	inline constexpr double ThreatReach = 600.0;
	inline constexpr int32 ShotTargets = 1000;

	struct FOpenFloor : IHopGround
	{
		virtual bool IsHopClear(int32, const FVector2D&, const FVector2D&) const override { return true; }
	};

	inline bool NotBlocked(const FVector2D&)
	{
		return false;
	}

	/** What flies and what the enemies of a fight need to act. */
	struct FArena
	{
		const FSimData& Data;
		FRng Rng;
		FProjectileField Shots;
		FShockwaveField Waves;
		TArray<FLogicEvent> Events;
		TArray<FProjectileContact> Contacts;
		TArray<FPulseTarget> Targets;
		TArray<FPulseHit> Hits;
		FOpenFloor Floor;

		FArena(const FSimData& InData, uint64 Seed) : Data(InData), Rng(Seed) {}

		/** What a warning of an enemy says to the player. */
		void Sense(const FEnemy& Enemy, const FSimPlayer& Player, FSight& Sight) const
		{
			const FEnemyParams& Params = Enemy.GetParams();
			if (!Enemy.IsAlive() || Params.Behavior == EEnemyBehavior::Shooter ||
				FVector2D::Distance(Enemy.GetPosition(), Player.Position) > ThreatReach)
			{
				return;
			}
			if (Enemy.GetPhase() == EEnemyPhase::Windup)
			{
				const double Length = Enemy.IsWaveAttack() ? Data.Rules.Tactics.WaveWindup : Params.Windup;
				const double Left = (1.0 - Enemy.GetWindupProgress()) * Length;
				Sight.bWarned |= Left <= Caution;
				Sight.bNow |= Left <= Lead;
			}
			Sight.bWarned |= Enemy.GetPhase() == EEnemyPhase::Active;
		}

		/** A projectile about to arrive is the moment to roll. */
		void SenseShots(const FSimPlayer& Player, FSight& Sight) const
		{
			for (const FProjectile& Shot : Shots.GetProjectiles())
			{
				const FVector2D Way = Player.Position - Shot.Position;
				if ((Way | Shot.Velocity) > 0.0 &&
					Way.Size() - Shot.Radius - Data.Catalog.PlayerRadius <= Shot.Velocity.Size() * ProjectileLead)
				{
					Sight.bNow = true;
				}
			}
		}

		void ListTargets(TConstArrayView<FEnemy*> Enemies)
		{
			Targets.Reset();
			for (const FEnemy* Enemy : Enemies)
			{
				if (Enemy->IsHittable())
				{
					Targets.Add({Enemy->GetId(), EPulseTargetKind::Enemy, Enemy->GetPosition(), Enemy->GetParams().Radius});
				}
			}
			for (const FProjectile& Shot : Shots.GetProjectiles())
			{
				Targets.Add({ShotTargets + Shot.Id, EPulseTargetKind::Projectile, Shot.Position, Shot.Radius});
			}
		}

		/** The swing and the Pulses of this step on the enemies and, if there is one, the boss. */
		void Harm(FSimPlayer& Player, TConstArrayView<FEnemy*> Enemies, FGuardian* Boss, int64 Step, FClock& Clock, FResult& Result)
		{
			const auto EnemyHealth = [&Enemies]()
			{
				double Sum = 0.0;
				for (const FEnemy* Enemy : Enemies)
				{
					Sum += Enemy->GetHealth();
				}
				return Sum;
			};
			const auto Health = [&EnemyHealth, Boss]() { return EnemyHealth() + (Boss ? Boss->GetHealth() : 0.0); };

			const double Before = Health();
			FStrikeSpec Strike;
			bool bSwingHurt = false;
			if (Player.GetStrike(Strike))
			{
				int32 Hurt = ApplyStrike(Strike, Enemies, Rng, Step, Events);
				if (Boss && Boss->IsHittable() &&
					IsInStrikeZone(
						Strike.AttackerPos, Strike.FacingYaw, Boss->GetPosition(), Boss->GetParams().Radius, Strike.Range, Strike.HalfArc))
				{
					Hurt += Boss->ReceiveHit(Strike.SwingId, Strike.Damage, Rng, Step, Events) > 0.0 ? 1 : 0;
				}
				if (Hurt > 0)
				{
					Player.Kit.NotifyBladeHit(Strike.SwingId);
					bSwingHurt = true;
				}
				TArray<int32, TInlineAllocator<MaxLiveProjectiles>> Cut;
				CutProjectiles(Strike, Shots, Cut, NotBlocked);
			}
			const double AfterBlade = Health();

			Hits.Reset();
			Player.Pulse.Advance(Dt, Data.Catalog.Pulse, {}, Targets, Step, Events, Hits);
			for (const FPulseHit& Hit : Hits)
			{
				Player.Kit.NotifyPulseHit(Hit);
				if (Hit.Kind == EPulseTargetKind::Boss && Boss)
				{
					Boss->ReceiveHit(Hit.ShotId, Hit.Damage, Rng, Step, Events);
				}
				else if (Hit.Kind == EPulseTargetKind::Projectile)
				{
					Shots.Remove(Hit.TargetId - ShotTargets);
				}
				for (FEnemy* Enemy : Enemies)
				{
					if (Hit.Kind == EPulseTargetKind::Enemy && Enemy->GetId() == Hit.TargetId)
					{
						Enemy->ReceivePulse(Hit.ShotId, Hit.Damage, Player.Position, Rng, Step, Events);
					}
				}
			}
			const double After = Health();

			Result.BladeDamage += Before - AfterBlade;
			Result.PulseDamage += AfterBlade - After;
			if (After < Before)
			{
				Clock.Harm(Step);
			}
			if (bSwingHurt)
			{
				Clock.Freeze(Data.HitStop);
			}
		}

		/** Turns, decisions, blows and movement of the enemies. */
		void StepEnemies(FSimPlayer& Player, TConstArrayView<FEnemy*> Enemies, int64 Step)
		{
			FEnemyContext Context;
			Context.PlayerPos = Player.Position;
			Context.PlayerRadius = Data.Catalog.PlayerRadius;
			Context.PlayerYaw = Player.Motion.GetYaw();
			Context.bHasPlayerYaw = true;
			Context.PlayerReach = Data.Catalog.Pulse.Range + Data.Catalog.Pulse.Radius;
			Context.Ground = &Floor;
			Context.bDodgeWindow = Player.Kit.GetDodgeOrigin(Context.DodgeOrigin);
			AssignAttackTurns(Enemies, Context, Data.Rules.Tactics, Rng);
			for (FEnemy* Enemy : Enemies)
			{
				FEnemyOutput Out;
				Enemy->Step(Dt, Context, Rng, Step, Events, Out);
				if (Out.bStrike && Player.TakeBlow(Out.Strike.Damage, Out.Strike.From, Out.Strike.Attack, Step))
				{
					Enemy->MarkStrikeLanded();
				}
				if (Out.bNearMiss)
				{
					Player.Dodged(Out.Strike.Attack, Step);
				}
				if (Out.bFireProjectile)
				{
					Shots.Spawn(Out.Projectile);
				}
				if (Out.bStartWave)
				{
					Waves.Spawn(Out.Wave);
				}
				FVector2D At = Enemy->GetPosition() + Enemy->GetVelocity() * Dt;
				const double Least = Enemy->GetParams().Radius + Data.Catalog.PlayerRadius;
				if (Enemy->IsAlive() && FVector2D::DistSquared(At, Player.Position) < FMath::Square(Least))
				{
					At = Player.Position + (At - Player.Position).GetSafeNormal() * Least;
				}
				Enemy->SetPosition(At);
			}
		}

		/** Projectiles and stone waves reaching the player. */
		void Fly(FSimPlayer& Player, int64 Step)
		{
			FProjectileTarget Target;
			Target.Position = Player.Position;
			Target.Radius = Data.Catalog.PlayerRadius;
			Target.bInvulnerable = Player.IsInvulnerable();
			Target.bDodgeWindow = Player.Kit.GetDodgeOrigin(Target.DodgeOrigin);
			FDodgedAttacks Dodged;
			Contacts.Reset();
			Shots.Advance(Dt, Target, Contacts, &Dodged);
			Waves.Advance(Dt, Target, [](const FShockwave&, const FVector2D&, const FVector2D&) { return false; }, Contacts, &Dodged);
			for (const FProjectileContact& Contact : Contacts)
			{
				Player.TakeBlow(Contact.Damage, Contact.Position, 0, Step);
			}
			for (const uint64 Attack : Dodged)
			{
				Player.Dodged(Attack, Step);
			}
		}
	};
} // namespace CenizaFightSim

#endif // WITH_DEV_AUTOMATION_TESTS
