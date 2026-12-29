#include "CenizaFightSim.h"

#include "CenizaDataRows.h"
#include "CenizaFixedStep.h"
#include "CenizaTestData.h"
#include "CenizaWorldData.h"
#include "CenizaZoneRows.h"

#if WITH_DEV_AUTOMATION_TESTS

/* The data of the simulated fights and the player that fights them. */

using namespace Ceniza;

namespace CenizaFightSim
{
	namespace
	{
		/** A swing starts this far from the edge of the foe at most, and the player walks in until this close. */
		constexpr double SwingGap = 180.0;
		constexpr double StandGap = 100.0;
		/** With the Pulse alone the player keeps between these. */
		constexpr double PulseNear = 500.0;
		constexpr double PulseFar = 800.0;
		/** No harm for this long and the fight is given up. */
		constexpr double StuckSeconds = 60.0;
	} // namespace

	bool FSimData::Load(FAutomationTestBase& Test)
	{
		FString BalanceCsv;
		FString EnemiesCsv;
		FString Guardian;
		FCenizaWorldTables Tables;
		const FString Folder = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"));
		if (!FFileHelper::LoadFileToString(BalanceCsv, *FPaths::Combine(Folder, TEXT("Balance.csv"))) ||
			!FFileHelper::LoadFileToString(EnemiesCsv, *FPaths::Combine(Folder, TEXT("Enemies.csv"))) ||
			!CenizaTestData::GuardianCsv(Guardian) || !CenizaWorldData::LoadTables(Tables))
		{
			return false;
		}
		Tables.Balance = CenizaTestData::MakeTable(Test, FCenizaBalanceRow::StaticStruct(), BalanceCsv);
		Tables.Guardian = CenizaTestData::MakeTable(Test, FCenizaGuardianRow::StaticStruct(), Guardian);
		FCenizaFeedbackTuning Feedback;
		if (!CenizaWorldData::BuildCatalog(Tables, Catalog) || !CenizaBalance::LoadPlayerTuning(Tables.Balance, Tuning) ||
			!CenizaBalance::LoadHealthTuning(Tables.Balance, Health) || !CenizaBalance::LoadFeedbackTuning(Tables.Balance, Feedback) ||
			!CenizaEnemyData::LoadEnemyRules(Tables.Balance, Rules))
		{
			return false;
		}
		HitStop = Feedback.HitStop;
		CenizaEnemyData::LoadEnemies(CenizaTestData::MakeTable(Test, FCenizaEnemyRow::StaticStruct(), EnemiesCsv), Enemies);
		return !Enemies.IsEmpty();
	}

	const FEnemyParams* FSimData::Find(FName Kind) const
	{
		const FCenizaEnemyDef* Def = Enemies.FindByPredicate([Kind](const FCenizaEnemyDef& One) { return One.Params.Name == Kind; });
		return Def ? &Def->Params : nullptr;
	}

	double FClock::SecondsAt(int64 StepIndex) const
	{
		return First == 0 ? 0.0 : (StepIndex - First) * FixedStepSeconds + Frozen;
	}

	bool FClock::IsStuck(int64 StepIndex) const
	{
		return (StepIndex - Last) * FixedStepSeconds > StuckSeconds;
	}

	FSimPlayer::FSimPlayer(const FSimData& InData, EStyle InStyle, int32 Temple, const FVector2D& Start)
		: Data(InData), Style(InStyle), Position(Start)
	{
		const TArray<double>& Factors = Data.Catalog.Economy.TempleDamageFactors;
		Factor = Factors.IsValidIndex(Temple - 1) ? Factors[Temple - 1] : 1.0;
		Motion.Reset(0.0);
		Kit.SetParams(Data.Catalog.Kit);
		Kit.Reset();
		// As many hearts as there can be: the fight is measured, not survived.
		Health.Restore(Data.Health.Params, Data.Health.Params.MaxHearts, MAX_int32);
	}

	void FSimPlayer::Step(
		const FSight& Sight, const FCombatFacts& Facts, TConstArrayView<FPulseTarget> Targets, int64 StepIndex, bool bRooted)
	{
		Events.Reset();
		Kit.Advance(FixedStepSeconds, Facts);
		const FVector2D Toward = Sight.Foe - Position;
		const double Distance = Toward.Size();
		const FVector2D Ahead = Distance > UE_DOUBLE_SMALL_NUMBER ? Toward / Distance : FVector2D(1.0, 0.0);
		const FVector2D Side(-Ahead.Y * Turn, Ahead.X * Turn);
		const double Gap = Distance - Sight.FoeRadius;

		FPlayerIntent Intent;
		Intent.bFaceTarget = true;
		Intent.TargetYaw = FMath::Atan2(Ahead.Y, Ahead.X);
		FVector2D Walk = FVector2D::ZeroVector;
		if (bRooted)
		{
			Intent.bFaceTarget = false;
		}
		else if (Style == EStyle::Pulse)
		{
			Walk = Side + Ahead * (Distance > PulseFar ? 1.0 : (Distance < PulseNear ? -1.0 : 0.0));
		}
		else if (!(Counters() && Sight.bWarned))
		{
			Walk = Gap > StandGap ? Ahead : FVector2D::ZeroVector;
			Intent.bAttackHeld = Gap <= SwingGap && !Sight.bArmored;
		}
		if (!bRooted && Counters() && Sight.bNow && Motion.GetDodge().GetPhase() == EDodgePhase::Ready)
		{
			Intent.bDodge = true;
			Walk = Side;
			Turn = -Turn;
		}
		// The camera looks along +X and is never turned: local Y is ahead, local X to the right.
		Intent.Move = FVector2D(Walk.Y, Walk.X).GetSafeNormal();
		Motion.Step(Intent, 0.0, Data.Tuning.Player, StepIndex, Events);
		if (Events.ContainsByPredicate([](const FLogicEvent& Event) { return Event.Type == ELogicEventType::DodgeStarted; }))
		{
			Kit.NotifyDodgeStarted(Position);
		}

		const FVector2D Push = Health.GetKnockbackVelocity(Data.Health.Params);
		const bool bSwinging = Motion.GetCombo().IsAttacking();
		if (!bRooted && UsesPulse() && Sight.bHittable && !Sight.bArmored && !Motion.GetDodge().IsDodging() && Push.IsNearlyZero() &&
			(Style == EStyle::Pulse || !bSwinging || Gap > SwingGap))
		{
			const FPulseAim Aim = AimPulse(Position, Intent.TargetYaw, &Sight.Foe, Targets, {}, Data.Catalog.Pulse);
			if (Pulse.TryFire(Position, Aim.Yaw, Factor, Data.Catalog.Pulse, StepIndex, Events, &Kit.GetMutableCharges()))
			{
				Motion.Interrupt(Aim.Yaw);
			}
		}
		if (!bRooted)
		{
			Position += (Motion.GetVelocity() + Push) * FixedStepSeconds;
		}
		Health.Advance(FixedStepSeconds);
	}

	bool FSimPlayer::GetStrike(FStrikeSpec& Out) const
	{
		const FCombo& Combo = Motion.GetCombo();
		if (!UsesBlade() || !Combo.IsHitWindowOpen())
		{
			return false;
		}
		FComboStepParams Swing = Combo.GetStepParams(Data.Tuning.Player.Combo);
		Swing.Damage *= Factor * Kit.GetBladeFactor(Combo.GetSwingId());
		Out = MakeStrikeSpec(Swing, Position, Motion.GetYaw(), Combo.GetSwingId());
		Out.bCounter = Kit.IsCounterBlow(Combo.GetSwingId());
		return true;
	}

	bool FSimPlayer::TakeBlow(double Quarters, const FVector2D& From, uint64 Attack, int64 StepIndex)
	{
		const FHurtContext Context{Position, false, Motion.IsInvulnerable(Data.Tuning.Player)};
		if (Health.TakeBlow({Quarters, From, INDEX_NONE}, Context, Data.Health.Params, StepIndex, Events) <= 0)
		{
			Dodged(Attack, StepIndex);
			return false;
		}
		++Blows;
		if (Health.IsDefeated())
		{
			Health.Revive();
		}
		return true;
	}

	void FSimPlayer::Dodged(uint64 Attack, int64 StepIndex)
	{
		PerfectDodges += Kit.NotifyAttackDodged(Attack, StepIndex, Events) ? 1 : 0;
	}

	void FSimPlayer::KeepOutOf(const FVector2D& Centre, double Radius)
	{
		const double Least = Radius + Data.Catalog.PlayerRadius;
		const FVector2D Away = Position - Centre;
		if (Away.SizeSquared() < FMath::Square(Least))
		{
			Position = Centre + (Away.IsNearlyZero() ? FVector2D(-1.0, 0.0) : Away.GetSafeNormal()) * Least;
		}
	}
} // namespace CenizaFightSim

#endif // WITH_DEV_AUTOMATION_TESTS
