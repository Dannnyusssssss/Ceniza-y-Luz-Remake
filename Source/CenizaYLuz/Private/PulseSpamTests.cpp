#include "CenizaBalance.h"
#include "CenizaDataRows.h"
#include "CenizaEnemy.h"
#include "CenizaEnemyData.h"
#include "CenizaFixedStep.h"
#include "CenizaGuardian.h"
#include "CenizaPulse.h"
#include "CenizaTestData.h"
#include "CenizaWorldData.h"
#include "CenizaZoneRows.h"

#if WITH_DEV_AUTOMATION_TESTS

DEFINE_LOG_CATEGORY_STATIC(LogCenizaBalanceSim, Log, All);

using namespace Ceniza;
using namespace CenizaTestData;

/*
 * A player who locks on, keeps about ten metres away walking in circles and casts the Pulse as soon as it is ready, never
 * rolling, played out with the numbers of Data/ against the Guardian and the Coloso. The Guardian twice: on an open floor,
 * where that distance can be kept, and in its own room.
 */

namespace
{
	constexpr double KeptDistance = 1000.0;
	constexpr int32 ShardTargets = 1000;

	struct FSpamPlayer
	{
		FVector2D Position = FVector2D::ZeroVector;
		double Turn = 1.0;
		double Walk = 0.0;
		double Invulnerable = 0.0;
		double InvulnerableAfterHit = 0.0;
		int32 Blows = 0;
		int32 Quarters = 0;

		void Circle(const FVector2D& Foe, const FBox2D* Room)
		{
			const FVector2D Away = (Position - Foe).GetSafeNormal();
			const FVector2D Tangent(-Away.Y * Turn, Away.X * Turn);
			const double Correction = FMath::Clamp((KeptDistance - FVector2D::Distance(Position, Foe)) / 100.0, -1.0, 1.0);
			Position += (Tangent + Away * Correction).GetSafeNormal() * (Walk * FixedStepSeconds);
			if (Room && !Room->IsInside(Position))
			{
				// Against a wall it goes round the other way.
				Turn = -Turn;
				Position.X = FMath::Clamp(Position.X, Room->Min.X, Room->Max.X);
				Position.Y = FMath::Clamp(Position.Y, Room->Min.Y, Room->Max.Y);
			}
		}

		bool CanBeHurt() const { return Invulnerable <= 0.0; }

		void Hurt(double Damage)
		{
			if (CanBeHurt())
			{
				++Blows;
				Quarters += FMath::RoundToInt32(Damage);
				Invulnerable = InvulnerableAfterHit;
			}
		}
	};

	struct FSpamResult
	{
		/** In the first minute. */
		int32 Blows = 0;
		int32 Quarters = 0;
		/** Those blows by attack: sweep, spikes, shards. */
		int32 By[3] = {};
		/** To the second stage (the Guardian, where the armour stops the Pulse) or to the defeat (the Coloso). */
		double Seconds = 0.0;
	};

	FSpamResult SpamGuardian(const FGameCatalog& Catalog, const FBossRoomDef& Room, FSpamPlayer Player)
	{
		FGuardian Boss;
		Boss.Setup(Catalog.Guardian, Room, false, 1);
		Player.Position = Room.Position - FVector2D(KeptDistance, 0.0);
		const FBox2D Floor = Room.Area.ExpandBy(-Catalog.PlayerRadius);
		FProjectileField Shards;
		FPulse Pulse;
		FRng Rng{20261227};
		TArray<FLogicEvent> Events;
		TArray<FPulseTarget> Targets;
		TArray<FPulseHit> Hits;
		TArray<FProjectileContact> Contacts;
		FGuardianOutput Out;
		FSpamResult Result;
		constexpr int32 Minute = 3600;
		for (int32 Step = 1; Step <= 10 * Minute && (Step <= Minute || Result.Seconds == 0.0); ++Step)
		{
			Events.Reset();
			Player.Invulnerable -= FixedStepSeconds;
			Player.Circle(Boss.GetPosition(), &Floor);
			Boss.Step(FixedStepSeconds, Player.Position, true, Step, Events, Out);
			const auto Note = [&Result, &Player, Step](EGuardianAttack Attack, double Damage)
			{
				if (Step <= Minute && Player.CanBeHurt())
				{
					++Result.By[static_cast<int32>(Attack)];
				}
				Player.Hurt(Damage);
			};
			if (Out.bStrike)
			{
				Note(Boss.GetAttack(), Out.Strike.Damage);
			}
			for (const FProjectileSpawn& Spawn : Out.Projectiles)
			{
				Shards.Spawn(Spawn);
			}
			Contacts.Reset();
			Shards.Advance(FixedStepSeconds, {Player.Position, Catalog.PlayerRadius, !Player.CanBeHurt()}, Contacts);
			for (const FProjectileContact& Contact : Contacts)
			{
				Note(EGuardianAttack::Shards, Contact.Damage);
			}

			Targets.Reset();
			Targets.Add({1, EPulseTargetKind::Boss, Boss.GetPosition(), Catalog.Guardian.Radius});
			for (const FProjectile& Shard : Shards.GetProjectiles())
			{
				Targets.Add({ShardTargets + Shard.Id, EPulseTargetKind::Projectile, Shard.Position, Shard.Radius});
			}
			const FVector2D Locked = Boss.GetPosition();
			const FPulseAim Aim = AimPulse(Player.Position, 0.0, &Locked, Targets, {}, Catalog.Pulse);
			Pulse.TryFire(Player.Position, Aim.Yaw, 1.0, Catalog.Pulse, Step, Events);
			Hits.Reset();
			Pulse.Advance(FixedStepSeconds, Catalog.Pulse, {}, Targets, Step, Events, Hits);
			for (const FPulseHit& Hit : Hits)
			{
				if (Hit.Kind == EPulseTargetKind::Boss)
				{
					Boss.ReceiveHit(Hit.ShotId, Hit.Damage, Rng, Step, Events);
				}
				else
				{
					Shards.Remove(Hit.TargetId - ShardTargets);
				}
			}

			if (Step == Minute)
			{
				Result.Blows = Player.Blows;
				Result.Quarters = Player.Quarters;
			}
			if (Result.Seconds == 0.0 && Boss.GetStage() == 2)
			{
				Result.Seconds = Step * FixedStepSeconds;
			}
		}
		return Result;
	}

	FSpamResult SpamColoso(const FGameCatalog& Catalog, const FEnemyParams& Params, const FEnemyRules& Rules, FSpamPlayer Player)
	{
		FEnemy Enemy;
		FVector2D At = FVector2D::ZeroVector;
		Enemy.Spawn(1, Params, Rules, At, 0.0, false);
		Player.Position = FVector2D(KeptDistance, 0.0);
		FEnemyContext Context;
		Context.PlayerRadius = Catalog.PlayerRadius;
		FPulse Pulse;
		FRng Rng{20261227};
		TArray<FLogicEvent> Events;
		TArray<FPulseTarget> Targets;
		TArray<FPulseHit> Hits;
		FEnemyOutput Out;
		FSpamResult Result;
		for (int32 Step = 1; Step <= 36000 && Enemy.IsAlive(); ++Step)
		{
			Events.Reset();
			Player.Invulnerable -= FixedStepSeconds;
			Player.Circle(At, nullptr);
			Context.PlayerPos = Player.Position;
			Enemy.Step(FixedStepSeconds, Context, Rng, Step, Events, Out);
			if (Out.bStrike && Player.CanBeHurt())
			{
				Player.Hurt(Out.Strike.Damage);
				Enemy.MarkStrikeLanded();
			}
			At += Enemy.GetVelocity() * FixedStepSeconds;
			Enemy.SetPosition(At);

			Targets.Reset();
			if (Enemy.IsHittable())
			{
				Targets.Add({1, EPulseTargetKind::Enemy, At, Params.Radius});
			}
			const FPulseAim Aim = AimPulse(Player.Position, 0.0, &At, Targets, {}, Catalog.Pulse);
			Pulse.TryFire(Player.Position, Aim.Yaw, 1.0, Catalog.Pulse, Step, Events);
			Hits.Reset();
			Pulse.Advance(FixedStepSeconds, Catalog.Pulse, {}, Targets, Step, Events, Hits);
			for (const FPulseHit& Hit : Hits)
			{
				Enemy.ReceiveHit(Hit.ShotId, Hit.Damage, Player.Position, Rng, Step, Events);
			}
			Result.Seconds = Step * FixedStepSeconds;
		}
		// The blows in a minute of this fight.
		Result.Blows = FMath::RoundToInt32(Player.Blows * 60.0 / FMath::Max(Result.Seconds, 1.0));
		Result.Quarters = Player.Quarters;
		return Result;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPulseSpamTest, "CenizaYLuz.Data.World.KeepingAwayWithThePulseIsAnswered",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FPulseSpamTest::RunTest(const FString& Parameters)
{
	FString BalanceCsv;
	FString EnemiesCsv;
	FString Guardian;
	FCenizaWorldTables Tables;
	if (!TestTrue(TEXT("The data can be read"),
			FFileHelper::LoadFileToString(BalanceCsv, *FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), TEXT("Balance.csv"))) &&
				FFileHelper::LoadFileToString(EnemiesCsv, *FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), TEXT("Enemies.csv"))) &&
				GuardianCsv(Guardian) && CenizaWorldData::LoadTables(Tables)))
	{
		return false;
	}
	Tables.Balance = MakeTable(*this, FCenizaBalanceRow::StaticStruct(), BalanceCsv);
	Tables.Guardian = MakeTable(*this, FCenizaGuardianRow::StaticStruct(), Guardian);
	FGameCatalog Catalog;
	CenizaWorldData::BuildCatalog(Tables, Catalog);
	const FBossRoomDef* Room = Catalog.FindBossRoom(BossIds::Guardian);
	FCenizaPlayerTuning Tuning;
	FCenizaHealthTuning Health;
	TArray<FCenizaEnemyDef> Enemies;
	FEnemyRules Rules;
	CenizaEnemyData::LoadEnemies(MakeTable(*this, FCenizaEnemyRow::StaticStruct(), EnemiesCsv), Enemies);
	CenizaEnemyData::LoadEnemyRules(Tables.Balance, Rules);
	const FCenizaEnemyDef* Coloso = Enemies.FindByPredicate([](const FCenizaEnemyDef& Def) { return Def.Params.Name == TEXT("Coloso"); });
	if (!TestTrue(TEXT("The numbers are complete"), Room && Coloso && CenizaBalance::LoadPlayerTuning(Tables.Balance, Tuning) &&
														CenizaBalance::LoadHealthTuning(Tables.Balance, Health)))
	{
		return false;
	}

	TArray<FString> Ranges;
	TestTrue(TEXT("The Guardian's numbers are in their ranges"), ValidateGuardian(Catalog.Guardian, Ranges));

	FSpamPlayer Player;
	Player.Walk = Tuning.Player.Movement.WalkSpeed;
	Player.InvulnerableAfterHit = Health.Params.InvulnerableAfterHit;

	// Today's fight with only the old Pulse (more harm, no longer wait), no answer to a player far away and a slam at once.
	FGameCatalog Old = Catalog;
	Old.Pulse.Damage = 14.0;
	Old.Pulse.CombatCooldown = Old.Pulse.Cooldown;
	Old.Guardian.FarDistance = 1.0e9;
	FEnemyParams OldColoso = Coloso->Params;
	OldColoso.ImpactDelay = 0.0;

	FBossRoomDef Open = *Room;
	Open.Area = FBox2D(Open.Position - FVector2D(20000.0), Open.Position + FVector2D(20000.0));
	const FSpamResult Before = SpamGuardian(Old, Open, Player);
	const FSpamResult After = SpamGuardian(Catalog, Open, Player);
	const FSpamResult RoomBefore = SpamGuardian(Old, *Room, Player);
	const FSpamResult RoomAfter = SpamGuardian(Catalog, *Room, Player);
	const FSpamResult ColosoBefore = SpamColoso(Old, OldColoso, Rules, Player);
	const FSpamResult ColosoAfter = SpamColoso(Catalog, Coloso->Params, Rules, Player);

	double ComboDamage = 0.0;
	double ComboSeconds = 0.0;
	for (const FComboStepParams& Swing : Tuning.Player.Combo.Steps)
	{
		ComboDamage += Swing.Damage;
		ComboSeconds += Swing.Duration;
	}
	const double PulseDps = Catalog.Pulse.Damage / Catalog.Pulse.CombatCooldown;
	const double ComboDps = ComboDamage / FMath::Max(ComboSeconds, FixedStepSeconds);

	const auto Report = [](const TCHAR* Where, const FSpamResult& Result)
	{
		UE_LOG(LogCenizaBalanceSim, Display,
			TEXT("Guardian, %s, first minute: %d blows (%d quarters; sweep %d, spikes %d, shards %d). Second stage at %.1f s."), Where,
			Result.Blows, Result.Quarters, Result.By[0], Result.By[1], Result.By[2], Result.Seconds);
	};
	Report(TEXT("open floor, before"), Before);
	Report(TEXT("open floor, after"), After);
	Report(TEXT("its room, before"), RoomBefore);
	Report(TEXT("its room, after"), RoomAfter);
	UE_LOG(LogCenizaBalanceSim, Display, TEXT("Coloso: defeated in %.1f s before, %.1f s after; blows per minute %d, %d."),
		ColosoBefore.Seconds, ColosoAfter.Seconds, ColosoBefore.Blows, ColosoAfter.Blows);
	UE_LOG(LogCenizaBalanceSim, Display, TEXT("Damage per second: Pulse %.2f (%.2f before), Blade combo %.2f."), PulseDps,
		Old.Pulse.Damage / Old.Pulse.CombatCooldown, ComboDps);

	TestTrue(TEXT("Keeping away now takes several blows a minute"), After.Blows >= 4 && RoomAfter.Blows >= 4);
	TestTrue(TEXT("More than before"), After.Quarters > Before.Quarters);
	TestTrue(TEXT("The Pulse is under a third of the Blade"), PulseDps < ComboDps / 3.0);
	TestTrue(TEXT("It takes far longer with it alone"),
		After.Seconds > 2.0 * Before.Seconds && ColosoAfter.Seconds > 2.0 * ColosoBefore.Seconds);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
