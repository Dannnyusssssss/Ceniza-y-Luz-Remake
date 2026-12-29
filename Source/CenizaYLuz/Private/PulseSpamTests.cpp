#include "CenizaBalance.h"
#include "CenizaCombatKit.h"
#include "CenizaDataRows.h"
#include "CenizaEnemy.h"
#include "CenizaEnemyData.h"
#include "CenizaFixedStep.h"
#include "CenizaGuardian.h"
#include "CenizaPulse.h"
#include "CenizaShockwave.h"
#include "CenizaTestData.h"
#include "CenizaWorldData.h"
#include "CenizaZoneRows.h"

#if WITH_DEV_AUTOMATION_TESTS

DEFINE_LOG_CATEGORY_STATIC(LogCenizaBalanceSim, Log, All);

using namespace Ceniza;
using namespace CenizaTestData;

/*
 * A player who locks on, keeps about ten metres away walking in circles and casts the Pulse as soon as it is ready, never
 * rolling and never using the Blade, played out with the numbers of Data/ against the Guardian and the Coloso. The Guardian
 * twice: on an open floor, where that distance can be kept, and in its own room. "Before" is the Pulse with no charges of
 * Light; "after", with them. More players try to get round them against a Coloso of a zone: one runs off to refill and
 * comes back, the others shoot from beyond where it would lose interest unhurt, up to the very end of the Pulse's reach.
 */

namespace
{
	constexpr double KeptDistance = 1000.0;
	constexpr int32 ShardTargets = 1000;
	/** How long a fight is played before giving it up as never won, in steps (ten minutes) and in seconds. */
	constexpr int32 CapSteps = 36000;
	constexpr double CapSeconds = CapSteps * FixedStepSeconds;

	/** The charges of Light of a fight, or none (the Pulse as it was before them). */
	struct FSpamKit
	{
		FCombatKit Kit;
		bool bCharges = false;

		FSpamKit(const FGameCatalog& Catalog, bool bInCharges) : bCharges(bInCharges)
		{
			Kit.SetParams(Catalog.Kit);
			Kit.Reset();
		}

		void Step(bool bEnemyAlerted, bool bBossFighting) { Kit.Advance(FixedStepSeconds, {bEnemyAlerted, false, bBossFighting}); }
		FPulseCharges* Charges() { return bCharges ? &Kit.GetMutableCharges() : nullptr; }
		void Note(const FPulseHit& Hit) { Kit.NotifyPulseHit(Hit); }
	};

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
		/** To the second stage (the Guardian, where the armour stops the Pulse) or to the defeat (the Coloso); CapSeconds: never. */
		double Seconds = 0.0;
	};

	FSpamResult SpamGuardian(const FGameCatalog& Catalog, const FBossRoomDef& Room, FSpamPlayer Player, bool bCharges)
	{
		FSpamKit Light(Catalog, bCharges);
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
		for (int32 Step = 1; Step <= CapSteps && (Step <= Minute || Result.Seconds == 0.0); ++Step)
		{
			Events.Reset();
			Player.Invulnerable -= FixedStepSeconds;
			Player.Circle(Boss.GetPosition(), &Floor);
			Boss.Step(FixedStepSeconds, Player.Position, true, Step, Events, Out);
			Light.Step(false, Boss.IsActive() && Boss.GetPhase() != EGuardianPhase::Dying);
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
			Pulse.TryFire(Player.Position, Aim.Yaw, 1.0, Catalog.Pulse, Step, Events, Light.Charges());
			Hits.Reset();
			Pulse.Advance(FixedStepSeconds, Catalog.Pulse, {}, Targets, Step, Events, Hits);
			for (const FPulseHit& Hit : Hits)
			{
				Light.Note(Hit);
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
		Result.Seconds = Result.Seconds == 0.0 ? CapSeconds : Result.Seconds;
		return Result;
	}

	/** How the player of a Coloso fight keeps its distance. */
	enum class ESpamStyle : uint8
	{
		/** Circles at ten metres and never leaves. */
		Stays,
		/** With no charge left it runs until the fight is over and they are full, and comes back. */
		RunsOffToRefill,
		/** Stands still beyond where the enemy loses interest, still within the Pulse. */
		FromBeyondInterest,
		/** Stands still where a shot only just reaches the edge of its body. */
		FromTheEndOfTheReach,
	};

	FSpamResult SpamColoso(const FGameCatalog& Catalog, const FEnemyParams& Params, const FEnemyRules& Rules, FSpamPlayer Player,
		bool bCharges, ESpamStyle Style = ESpamStyle::Stays, double RunSpeed = 0.0, bool bWoundedAnswer = true)
	{
		FSpamKit Light(Catalog, bCharges);
		FEnemy Enemy;
		FVector2D At = FVector2D::ZeroVector;
		// One of a zone for the players who play with its senses; the arena's (never lets go) for the one who stays.
		Enemy.Spawn(1, Params, Rules, At, 0.0, Style != ESpamStyle::Stays);
		const bool bSniper = Style == ESpamStyle::FromBeyondInterest || Style == ESpamStyle::FromTheEndOfTheReach;
		const double Reach = Catalog.Pulse.Range + Catalog.Pulse.Radius;
		const double From =
			Style == ESpamStyle::FromTheEndOfTheReach ? Reach + Params.Radius - 1.0 : Params.DetectRange * Rules.LoseInterestFactor + 30.0;
		Player.Position = FVector2D(bSniper ? From : KeptDistance, 0.0);
		bool bRunning = false;
		FEnemyContext Context;
		Context.PlayerRadius = Catalog.PlayerRadius;
		Context.PlayerReach = bWoundedAnswer ? Reach : 0.0;
		FShockwaveField Waves;
		TArray<FProjectileContact> Contacts;
		FPulse Pulse;
		FRng Rng{20261227};
		TArray<FLogicEvent> Events;
		TArray<FPulseTarget> Targets;
		TArray<FPulseHit> Hits;
		FEnemyOutput Out;
		FSpamResult Result;
		for (int32 Step = 1; Step <= CapSteps && Enemy.IsAlive(); ++Step)
		{
			Events.Reset();
			Player.Invulnerable -= FixedStepSeconds;
			Light.Step(Enemy.IsAlerted() && Enemy.IsAlive(), false);
			bool bShoots = true;
			if (Style == ESpamStyle::Stays)
			{
				Player.Circle(At, nullptr);
			}
			else if (Style == ESpamStyle::RunsOffToRefill)
			{
				bRunning = !Light.Kit.GetCharges().CanFire() || (bRunning && Light.Kit.IsInCombat());
				const FVector2D Away = (Player.Position - At).GetSafeNormal();
				const double Distance = FVector2D::Distance(Player.Position, At);
				if (bRunning || Distance > KeptDistance)
				{
					Player.Position += Away * ((bRunning ? RunSpeed : -RunSpeed) * FixedStepSeconds);
				}
				bShoots = !bRunning && Distance <= KeptDistance * 1.1;
			}
			Context.PlayerPos = Player.Position;
			Enemy.Step(FixedStepSeconds, Context, Rng, Step, Events, Out);
			if (Out.bStrike && Player.CanBeHurt())
			{
				Player.Hurt(Out.Strike.Damage);
				Enemy.MarkStrikeLanded();
			}
			At += Enemy.GetVelocity() * FixedStepSeconds;
			Enemy.SetPosition(At);
			if (Out.bStartWave)
			{
				Waves.Spawn(Out.Wave);
			}
			Contacts.Reset();
			Waves.Advance(
				FixedStepSeconds, {Player.Position, Catalog.PlayerRadius, !Player.CanBeHurt()},
				[](const FShockwave&, const FVector2D&, const FVector2D&) { return false; }, Contacts);
			for (const FProjectileContact& Contact : Contacts)
			{
				Player.Hurt(Contact.Damage);
			}

			Targets.Reset();
			if (Enemy.IsHittable())
			{
				Targets.Add({1, EPulseTargetKind::Enemy, At, Params.Radius});
			}
			// Looking at the enemy: at the very end of the reach it is too far to lock on, not to hit.
			const FVector2D Look = At - Player.Position;
			const FPulseAim Aim = AimPulse(Player.Position, FMath::Atan2(Look.Y, Look.X), &At, Targets, {}, Catalog.Pulse);
			if (bShoots)
			{
				Pulse.TryFire(Player.Position, Aim.Yaw, 1.0, Catalog.Pulse, Step, Events, Light.Charges());
			}
			Hits.Reset();
			Pulse.Advance(FixedStepSeconds, Catalog.Pulse, {}, Targets, Step, Events, Hits);
			for (const FPulseHit& Hit : Hits)
			{
				Light.Note(Hit);
				Enemy.ReceivePulse(Hit.ShotId, Hit.Damage, Player.Position, Rng, Step, Events);
			}
			Result.Seconds = Step * FixedStepSeconds;
		}
		// The blows in a minute of this fight.
		Result.Blows = FMath::RoundToInt32(Player.Blows * 60.0 / FMath::Max(Result.Seconds, 1.0));
		Result.Quarters = Player.Quarters;
		Result.Seconds = Enemy.IsAlive() ? CapSeconds : Result.Seconds;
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
	// Nor the stone wave and the front that resists.
	FEnemyRules OldRules = Rules;
	OldRules.Tactics = FEnemyTactics();

	FBossRoomDef Open = *Room;
	Open.Area = FBox2D(Open.Position - FVector2D(20000.0), Open.Position + FVector2D(20000.0));
	const FSpamResult Before = SpamGuardian(Old, Open, Player, false);
	const FSpamResult After = SpamGuardian(Catalog, Open, Player, true);
	const FSpamResult RoomBefore = SpamGuardian(Old, *Room, Player, false);
	const FSpamResult RoomAfter = SpamGuardian(Catalog, *Room, Player, true);
	const FSpamResult ColosoBefore = SpamColoso(Old, OldColoso, OldRules, Player, false, ESpamStyle::Stays, 0.0, false);
	const FSpamResult ColosoAfter = SpamColoso(Catalog, Coloso->Params, Rules, Player, true);
	const double Run = Tuning.Player.Movement.RunSpeed;
	const FSpamResult Refilling = SpamColoso(Catalog, Coloso->Params, Rules, Player, true, ESpamStyle::RunsOffToRefill, Run);
	const FSpamResult Sniping = SpamColoso(Catalog, Coloso->Params, Rules, Player, true, ESpamStyle::FromBeyondInterest, Run);
	const FSpamResult FromTheEnd = SpamColoso(Catalog, Coloso->Params, Rules, Player, true, ESpamStyle::FromTheEndOfTheReach, Run);
	const FSpamResult Unanswered = SpamColoso(Catalog, Coloso->Params, Rules, Player, true, ESpamStyle::FromBeyondInterest, Run, false);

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
	UE_LOG(LogCenizaBalanceSim, Display, TEXT("Coloso of a zone: running off to refill %.1f s; from beyond its interest %.1f s."),
		Refilling.Seconds, Sniping.Seconds);
	UE_LOG(LogCenizaBalanceSim, Display,
		TEXT("Coloso shot from beyond its interest: %d blows a minute (%.1f s); from the end of the reach %d (%.1f s); if it did not ")
			TEXT("answer, %d blows and %.1f s."),
		Sniping.Blows, Sniping.Seconds, FromTheEnd.Blows, FromTheEnd.Seconds, Unanswered.Blows, Unanswered.Seconds);
	UE_LOG(LogCenizaBalanceSim, Display, TEXT("Damage per second: Pulse %.2f (%.2f before), Blade combo %.2f."), PulseDps,
		Old.Pulse.Damage / Old.Pulse.CombatCooldown, ComboDps);

	TestTrue(TEXT("Keeping away now takes several blows a minute"), After.Blows >= 4 && RoomAfter.Blows >= 4);
	TestTrue(TEXT("More than before"), After.Quarters > Before.Quarters);
	TestTrue(TEXT("The Pulse is under a third of the Blade"), PulseDps < ComboDps / 3.0);
	TestTrue(TEXT("It takes far longer with it alone"),
		After.Seconds > 2.0 * Before.Seconds && ColosoAfter.Seconds > 2.0 * ColosoBefore.Seconds);
	TestTrue(TEXT("With the charges, keeping away and nothing else never gets there"),
		After.Seconds >= CapSeconds && RoomAfter.Seconds >= CapSeconds && ColosoAfter.Seconds >= CapSeconds);
	TestTrue(TEXT("Running off to refill takes more than twice as long as the old Pulse"), Refilling.Seconds > 2.0 * ColosoBefore.Seconds);
	TestTrue(TEXT("Shot from beyond its interest it answers with blows"), Sniping.Blows >= 4 && FromTheEnd.Blows >= 4);
	TestTrue(TEXT("And shooting from there and nothing else never gets there"),
		Sniping.Seconds >= CapSeconds && FromTheEnd.Seconds >= CapSeconds);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
