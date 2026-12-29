#include "CenizaEnemyData.h"

#include "CenizaBalanceReader.h"
#include "Engine/DataTable.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaEnemyData, Log, All);

const FCenizaEnemyDef* FCenizaArenaData::FindEnemy(FName Kind) const
{
	return Enemies.FindByPredicate([Kind](const FCenizaEnemyDef& Def) { return Def.Params.Name == Kind; });
}

namespace CenizaEnemyData
{
	const TCHAR* const EnemiesTablePath = TEXT("/Game/Data/DT_Enemies.DT_Enemies");
	const TCHAR* const WavesTablePath = TEXT("/Game/Data/DT_Waves.DT_Waves");

	namespace
	{
		/** Most enemies of one kind in one group of a wave: a typo like 300 must not fill the arena. */
		constexpr int32 MaxGroupCount = 20;
		/** Highest wave number: the waves are numbered from 1 and a huge number would only be a typo. */
		constexpr int32 MaxWaveNumber = 99;

		void ReportError(const FString& Message, TArray<FString>* OutErrors)
		{
			UE_LOG(LogCenizaEnemyData, Error, TEXT("%s"), *Message);
			if (OutErrors)
			{
				OutErrors->Add(Message);
			}
		}

		/** A row of DT_Balance bound to the member of a struct it fills. */
		template<typename TStruct>
		struct TField
		{
			const TCHAR* Row;
			double TStruct::* Member;
		};

		const TField<Ceniza::FEnemyRules> RuleFields[] = {
			{TEXT("Enemy.Stagger"), &Ceniza::FEnemyRules::Stagger},
			{TEXT("Enemy.KnockbackSpeed"), &Ceniza::FEnemyRules::KnockbackSpeed},
			{TEXT("Enemy.KnockbackDamping"), &Ceniza::FEnemyRules::KnockbackDamping},
			{TEXT("Enemy.DissolveTime"), &Ceniza::FEnemyRules::DissolveTime},
			{TEXT("Enemy.SpawnTime"), &Ceniza::FEnemyRules::SpawnTime},
			{TEXT("Enemy.LoseInterestFactor"), &Ceniza::FEnemyRules::LoseInterestFactor},
			{TEXT("Enemy.TurnRate"), &Ceniza::FEnemyRules::TurnRate},
			{TEXT("Enemy.ApproachKeepFraction"), &Ceniza::FEnemyRules::ApproachKeepFraction},
			{TEXT("Enemy.CircleSpeedFactor"), &Ceniza::FEnemyRules::CircleSpeedFactor},
			{TEXT("Enemy.CircleEnterMargin"), &Ceniza::FEnemyRules::CircleEnterMargin},
			{TEXT("Enemy.CircleSmoothing"), &Ceniza::FEnemyRules::CircleSmoothing},
			{TEXT("Enemy.CircleBreakFactor"), &Ceniza::FEnemyRules::CircleBreakFactor},
			{TEXT("Enemy.CircleResumeFactor"), &Ceniza::FEnemyRules::CircleResumeFactor},
			{TEXT("Enemy.ShooterAimDelay"), &Ceniza::FEnemyRules::ShooterAimDelay},
			{TEXT("Enemy.KnockbackStopSpeed"), &Ceniza::FEnemyRules::KnockbackStopSpeed},
			{TEXT("Enemy.MuzzleGap"), &Ceniza::FEnemyRules::MuzzleGap},
			{TEXT("Enemy.ReducedFadeShare"), &Ceniza::FEnemyRules::ReducedFadeShare},
		};

		const TField<Ceniza::FEnemyTactics> TacticsFields[] = {
			{TEXT("Tactics.WaitDistance"), &Ceniza::FEnemyTactics::WaitDistance},
			{TEXT("Coloso.PulseFrontFactor"), &Ceniza::FEnemyTactics::PulseFrontFactor},
			{TEXT("Coloso.PulseFrontHalfAngle"), &Ceniza::FEnemyTactics::PulseFrontHalfAngle},
			{TEXT("Coloso.WaveMinDistance"), &Ceniza::FEnemyTactics::WaveMinDistance},
			{TEXT("Coloso.WaveCooldown"), &Ceniza::FEnemyTactics::WaveCooldown},
			{TEXT("Coloso.WaveWindup"), &Ceniza::FEnemyTactics::WaveWindup},
			{TEXT("Coloso.WaveRecover"), &Ceniza::FEnemyTactics::WaveRecover},
			{TEXT("Coloso.WaveSpeed"), &Ceniza::FEnemyTactics::WaveSpeed},
			{TEXT("Coloso.WaveRange"), &Ceniza::FEnemyTactics::WaveRange},
			{TEXT("Coloso.WaveHalfWidth"), &Ceniza::FEnemyTactics::WaveHalfWidth},
			{TEXT("Coloso.WaveDamage"), &Ceniza::FEnemyTactics::WaveDamage},
			{TEXT("Acechador.FlankMinAngle"), &Ceniza::FEnemyTactics::FlankMinAngle},
			{TEXT("Acechador.FlankMaxAngle"), &Ceniza::FEnemyTactics::FlankMaxAngle},
			{TEXT("Tirador.HopTriggerDistance"), &Ceniza::FEnemyTactics::HopTriggerDistance},
			{TEXT("Tirador.HopDistance"), &Ceniza::FEnemyTactics::HopDistance},
			{TEXT("Tirador.HopDuration"), &Ceniza::FEnemyTactics::HopDuration},
			{TEXT("Tirador.HopCooldown"), &Ceniza::FEnemyTactics::HopCooldown},
		};
		/** The two counts of the turns (whole numbers). */
		const TCHAR* const MaxAttackersRow = TEXT("Tactics.MaxAttackers");
		const TCHAR* const MaxHeavyRow = TEXT("Tactics.MaxHeavyAttackers");

		const TField<Ceniza::FArenaRules> ArenaFields[] = {
			{TEXT("Arena.FirstDelay"), &Ceniza::FArenaRules::FirstDelay},
			{TEXT("Arena.Intermission"), &Ceniza::FArenaRules::Intermission},
			{TEXT("Arena.LoopHealthFactor"), &Ceniza::FArenaRules::LoopHealthFactor},
			{TEXT("Arena.MinSpawnDistance"), &Ceniza::FArenaRules::MinSpawnDistance},
		};

		const TField<Ceniza::FLockParams> LockFields[] = {
			{TEXT("LockOn.Range"), &Ceniza::FLockParams::Range},
			{TEXT("LockOn.HalfAngle"), &Ceniza::FLockParams::HalfAngle},
			{TEXT("LockOn.LoseRange"), &Ceniza::FLockParams::LoseRange},
			{TEXT("LockOn.SwitchCooldown"), &Ceniza::FLockParams::SwitchCooldown},
		};

		/** The value of a row if it exists, is finite and lies between its Min and Max; else an error and false. */
		bool ReadRow(const UDataTable& Table, const TCHAR* Name, double& OutValue, TArray<FString>* OutErrors)
		{
			const FCenizaBalanceRow* Row = Table.FindRow<FCenizaBalanceRow>(FName(Name), TEXT("EnemyData"), false);
			if (!Row)
			{
				ReportError(FString::Printf(TEXT("Balance row missing: %s (the default stays)."), Name), OutErrors);
				return false;
			}
			const double Value = Row->Value;
			if (!FMath::IsFinite(Value) || Value < Row->Min || Value > Row->Max)
			{
				ReportError(FString::Printf(TEXT("Balance row %s = %g is outside its range [%g, %g] (the default stays)."), Name, Value,
								static_cast<double>(Row->Min), static_cast<double>(Row->Max)),
					OutErrors);
				return false;
			}
			OutValue = Value;
			return true;
		}

		template<typename TStruct, int32 N>
		bool ReadFields(const UDataTable* Balance, const TField<TStruct> (&Fields)[N], TStruct& Out, TArray<FString>* OutErrors)
		{
			if (!Balance)
			{
				ReportError(TEXT("DT_Balance is not available: the defaults stay."), OutErrors);
				return false;
			}
			bool bAllGood = true;
			for (const TField<TStruct>& Field : Fields)
			{
				double Value = 0.0;
				if (ReadRow(*Balance, Field.Row, Value, OutErrors))
				{
					Out.*(Field.Member) = Value;
				}
				else
				{
					bAllGood = false;
				}
			}
			return bAllGood;
		}

		bool ReadCount(const UDataTable& Table, const TCHAR* Name, int32& Out, TArray<FString>* OutErrors)
		{
			double Value = 0.0;
			if (!ReadRow(Table, Name, Value, OutErrors))
			{
				return false;
			}
			Out = FMath::RoundToInt32(Value);
			return true;
		}

		/** The group tactics. A number that is wrong keeps its default (a trick without it stays off). */
		bool LoadTactics(const UDataTable& Balance, Ceniza::FEnemyTactics& Out, TArray<FString>* OutErrors)
		{
			Ceniza::FEnemyTactics Read;
			bool bGood = ReadFields(&Balance, TacticsFields, Read, OutErrors);
			bGood = ReadCount(Balance, MaxAttackersRow, Read.MaxAttackers, OutErrors) && bGood;
			bGood = ReadCount(Balance, MaxHeavyRow, Read.MaxHeavyAttackers, OutErrors) && bGood;
			if (!Ceniza::IsEnemyTacticsValid(Read))
			{
				ReportError(TEXT("The tactics of DT_Balance do not make sense together: the defaults stay."), OutErrors);
				Read = Ceniza::FEnemyTactics();
				bGood = false;
			}
			Out = Read;
			return bGood;
		}
	} // namespace

	bool LoadEnemyRules(const UDataTable* Balance, Ceniza::FEnemyRules& Out, TArray<FString>* OutErrors)
	{
		// A number that is wrong keeps its default; the set as a whole must still make sense to the logic.
		Ceniza::FEnemyRules Read;
		bool bGood = ReadFields(Balance, RuleFields, Read, OutErrors);
		if (!Ceniza::IsEnemyRulesValid(Read))
		{
			ReportError(TEXT("The enemy rules of DT_Balance do not make sense together (see Enemy.*): the defaults stay."), OutErrors);
			Read = Ceniza::FEnemyRules();
			bGood = false;
		}
		if (Balance)
		{
			bGood = LoadTactics(*Balance, Read.Tactics, OutErrors) && bGood;
		}
		Out = Read;
		return bGood;
	}

	bool LoadArenaRules(const UDataTable* Balance, Ceniza::FArenaRules& Out, TArray<FString>* OutErrors)
	{
		Out = Ceniza::FArenaRules();
		return ReadFields(Balance, ArenaFields, Out, OutErrors);
	}

	bool LoadLockParams(const UDataTable* Balance, Ceniza::FLockParams& Out, TArray<FString>* OutErrors)
	{
		Out = Ceniza::FLockParams();
		return ReadFields(Balance, LockFields, Out, OutErrors);
	}

	bool LoadDummyStartDistance(const UDataTable* Balance, double& Out)
	{
		return Balance && ReadRow(*Balance, TEXT("Dummy.StartDistance"), Out, nullptr) && Out > 0.0;
	}

	void GetRequiredRows(TArray<FName>& Out)
	{
		for (const TField<Ceniza::FEnemyRules>& Field : RuleFields)
		{
			Out.Add(FName(Field.Row));
		}
		for (const TField<Ceniza::FEnemyTactics>& Field : TacticsFields)
		{
			Out.Add(FName(Field.Row));
		}
		Out.Add(FName(MaxAttackersRow));
		Out.Add(FName(MaxHeavyRow));
		for (const TField<Ceniza::FArenaRules>& Field : ArenaFields)
		{
			Out.Add(FName(Field.Row));
		}
		for (const TField<Ceniza::FLockParams>& Field : LockFields)
		{
			Out.Add(FName(Field.Row));
		}
		Out.Add(TEXT("Dummy.StartDistance"));
	}

	bool ParseHexColor(const FString& Text, FLinearColor& Out)
	{
		const FString Clean = Text.TrimStartAndEnd();
		if (Clean.Len() != 7 || Clean[0] != TEXT('#'))
		{
			return false;
		}
		for (int32 Index = 1; Index < 7; ++Index)
		{
			if (!FChar::IsHexDigit(Clean[Index]))
			{
				return false;
			}
		}
		Out = FLinearColor::FromSRGBColor(FColor::FromHex(Clean));
		return true;
	}

	bool ConvertEnemyRow(FName RowName, const FCenizaEnemyRow& Row, FCenizaEnemyDef& Out, FString& OutError)
	{
		const FString Name = RowName.ToString();
		Ceniza::FEnemyParams P;
		P.Name = RowName;
		if (!Ceniza::TryParseEnemyBehavior(Row.Behavior.ToString(), P.Behavior))
		{
			OutError = FString::Printf(
				TEXT("Enemy %s: Behavior '%s' is not Charger, Circler, Brute or Shooter."), *Name, *Row.Behavior.ToString());
			return false;
		}
		if (Row.NameKey.IsNone())
		{
			OutError = FString::Printf(TEXT("Enemy %s: NameKey is empty."), *Name);
			return false;
		}
		P.MaxHealth = Row.MaxHealth;
		P.Radius = Row.Radius;
		P.Speed = Row.Speed;
		P.DetectRange = Row.DetectRange;
		P.AttackRange = Row.AttackRange;
		P.Windup = Row.Windup;
		P.Active = Row.Active;
		P.ImpactDelay = Row.ImpactDelay;
		P.Recover = Row.Recover;
		P.Damage = Row.Damage;
		P.HitRadius = Row.HitRadius;
		P.bStaggerable = Row.Staggerable;
		P.KnockbackTaken = Row.KnockbackTaken;
		P.SparksMin = Row.SparksMin;
		P.SparksMax = Row.SparksMax;
		P.LungeSpeed = Row.LungeSpeed;
		P.CircleRadius = Row.CircleRadius;
		P.CircleTimeMin = Row.CircleTimeMin;
		P.CircleTimeMax = Row.CircleTimeMax;
		P.DashSpeed = Row.DashSpeed;
		P.SlamReach = Row.SlamReach;
		P.PreferredRangeMin = Row.PreferredRangeMin;
		P.PreferredRangeMax = Row.PreferredRangeMax;
		P.ProjectileSpeed = Row.ProjectileSpeed;
		P.ProjectileRadius = Row.ProjectileRadius;
		P.ProjectileLifetime = Row.ProjectileLifetime;
		if (!Ceniza::IsEnemyParamsValid(P))
		{
			OutError = FString::Printf(
				TEXT("Enemy %s: the numbers do not make sense for a %s (see Data/Enemies.csv)."), *Name, *Row.Behavior.ToString());
			return false;
		}

		FCenizaEnemyDef Def;
		Def.Params = P;
		Def.NameKey = Row.NameKey;
		if (!ParseHexColor(Row.BodyColor, Def.BodyColor) || !ParseHexColor(Row.AccentColor, Def.AccentColor) ||
			!ParseHexColor(Row.GlowColor, Def.GlowColor))
		{
			OutError = FString::Printf(TEXT("Enemy %s: BodyColor, AccentColor and GlowColor must be #RRGGBB."), *Name);
			return false;
		}
		Out = Def;
		return true;
	}

	int32 LoadEnemies(const UDataTable* Table, TArray<FCenizaEnemyDef>& Out, TArray<FString>* OutErrors)
	{
		Out.Reset();
		if (!Table)
		{
			ReportError(FString::Printf(TEXT("Could not load %s: there are no enemies."), EnemiesTablePath), OutErrors);
			return 0;
		}
		if (Table->GetRowStruct() != FCenizaEnemyRow::StaticStruct())
		{
			ReportError(TEXT("DT_Enemies does not use FCenizaEnemyRow: there are no enemies."), OutErrors);
			return 0;
		}
		Table->ForeachRow<FCenizaEnemyRow>(TEXT("EnemyData"),
			[&Out, OutErrors](const FName& Name, const FCenizaEnemyRow& Row)
			{
				FCenizaEnemyDef Def;
				FString Error;
				if (ConvertEnemyRow(Name, Row, Def, Error))
				{
					Out.Add(Def);
				}
				else
				{
					ReportError(Error + TEXT(" It will not appear."), OutErrors);
				}
			});
		return Out.Num();
	}

	int32 LoadWaves(
		const UDataTable* Table, TConstArrayView<FCenizaEnemyDef> Enemies, TArray<Ceniza::FWaveGroup>& Out, TArray<FString>* OutErrors)
	{
		Out.Reset();
		if (!Table)
		{
			ReportError(FString::Printf(TEXT("Could not load %s: there are no waves."), WavesTablePath), OutErrors);
			return 0;
		}
		if (Table->GetRowStruct() != FCenizaWaveRow::StaticStruct())
		{
			ReportError(TEXT("DT_Waves does not use FCenizaWaveRow: there are no waves."), OutErrors);
			return 0;
		}
		Table->ForeachRow<FCenizaWaveRow>(TEXT("EnemyData"),
			[&Out, Enemies, OutErrors](const FName& Name, const FCenizaWaveRow& Row)
			{
				const bool bKnownKind =
					Enemies.ContainsByPredicate([&Row](const FCenizaEnemyDef& Def) { return Def.Params.Name == Row.Kind; });
				if (!bKnownKind)
				{
					ReportError(FString::Printf(TEXT("Wave group %s: the kind '%s' is not an enemy of DT_Enemies. It will not appear."),
									*Name.ToString(), *Row.Kind.ToString()),
						OutErrors);
					return;
				}
				if (Row.Wave < 1 || Row.Wave > MaxWaveNumber || Row.Count < 1 || Row.Count > MaxGroupCount)
				{
					ReportError(
						FString::Printf(TEXT("Wave group %s: Wave must be 1 to %d and Count 1 to %d (is %d and %d). It will not appear."),
							*Name.ToString(), MaxWaveNumber, MaxGroupCount, Row.Wave, Row.Count),
						OutErrors);
					return;
				}
				Ceniza::FWaveGroup Group;
				Group.Wave = Row.Wave;
				Group.Kind = Row.Kind;
				Group.Count = Row.Count;
				Out.Add(Group);
			});
		return Out.Num();
	}

	bool LoadAll(FCenizaArenaData& Out)
	{
		Out = FCenizaArenaData();
		const UDataTable* Balance = CenizaBalance::LoadBalanceTable();
		bool bGood = LoadEnemyRules(Balance, Out.Rules);
		bGood = LoadArenaRules(Balance, Out.Arena) && bGood;
		bGood = LoadLockParams(Balance, Out.Lock) && bGood;

		const UDataTable* Enemies = LoadObject<UDataTable>(nullptr, EnemiesTablePath);
		const UDataTable* Waves = LoadObject<UDataTable>(nullptr, WavesTablePath);
		const int32 EnemyRows = Enemies ? Enemies->GetRowMap().Num() : 0;
		bGood = LoadEnemies(Enemies, Out.Enemies) == EnemyRows && EnemyRows > 0 && bGood;
		const int32 WaveRows = Waves ? Waves->GetRowMap().Num() : 0;
		bGood = LoadWaves(Waves, Out.Enemies, Out.Waves) == WaveRows && WaveRows > 0 && bGood;
		return bGood;
	}
} // namespace CenizaEnemyData
