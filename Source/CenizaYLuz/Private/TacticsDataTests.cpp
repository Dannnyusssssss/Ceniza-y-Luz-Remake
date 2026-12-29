#include "CenizaAttackTurns.h"
#include "CenizaBalance.h"
#include "CenizaDataRows.h"
#include "CenizaEnemy.h"
#include "CenizaEnemyData.h"
#include "CenizaFixedStep.h"
#include "CenizaShockwave.h"
#include "CenizaTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

DEFINE_LOG_CATEGORY_STATIC(LogCenizaPressureSim, Log, All);

using namespace Ceniza;
using namespace CenizaTestData;

/* The numbers of the tactics in Data/, and how hard a group presses with them and as it did before. */

namespace
{
	constexpr auto TacticsDataFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	struct FData
	{
		TArray<FCenizaEnemyDef> Enemies;
		FEnemyRules Rules;
		TArray<FString> Errors;
		bool bRead = false;
	};

	FData Read(FAutomationTestBase& Test)
	{
		FData Data;
		FString Balance;
		FString Enemies;
		if (FFileHelper::LoadFileToString(Balance, *FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), TEXT("Balance.csv"))) &&
			FFileHelper::LoadFileToString(Enemies, *FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), TEXT("Enemies.csv"))))
		{
			CenizaEnemyData::LoadEnemies(MakeTable(Test, FCenizaEnemyRow::StaticStruct(), Enemies), Data.Enemies);
			Data.bRead =
				CenizaEnemyData::LoadEnemyRules(MakeTable(Test, FCenizaBalanceRow::StaticStruct(), Balance), Data.Rules, &Data.Errors);
		}
		return Data;
	}

	struct FPressure
	{
		double AttacksPerMinute = 0.0;
		int32 MostAtOnce = 0;
		int32 MostHeavy = 0;
	};

	/**
	 * A group pressing a player who never falls, for three minutes: standing still, or walking a circle of 3 m (bWalks).
	 * bTurns false: everyone attacks when it likes and with no tricks, as before. The leap has free floor.
	 */
	FPressure Press(const FData& Data, TConstArrayView<const TCHAR*> Kinds, bool bTurns, bool bWalks)
	{
		struct FOpenFloor : IHopGround
		{
			virtual bool IsHopClear(int32, const FVector2D&, const FVector2D&) const override { return true; }
		};
		const FOpenFloor Floor;
		FEnemyRules Rules = Data.Rules;
		if (!bTurns)
		{
			Rules.Tactics = FEnemyTactics();
		}
		TArray<FEnemy> Enemies;
		for (int32 Index = 0; Index < Kinds.Num(); ++Index)
		{
			const FName Kind(Kinds[Index]);
			const FCenizaEnemyDef* Def =
				Data.Enemies.FindByPredicate([Kind](const FCenizaEnemyDef& Candidate) { return Candidate.Params.Name == Kind; });
			if (Def)
			{
				const double Angle = UE_DOUBLE_TWO_PI * Index / Kinds.Num();
				Enemies.AddDefaulted_GetRef().Spawn(
					Index + 1, Def->Params, Rules, FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 800.0, 0.0, false);
			}
		}
		FEnemyContext Context;
		Context.PlayerRadius = 40.0;
		Context.bHasPlayerYaw = bTurns;
		Context.Ground = &Floor;
		FRng Rng{20261228};
		TArray<FLogicEvent> Events;
		FPressure Result;
		int32 Attacks = 0;
		constexpr int32 Steps = 3 * 3600;
		for (int32 Step = 1; Step <= Steps; ++Step)
		{
			// The walk is a circle of 3 m radius at 3 m/s, looking where it goes.
			const double Turn = Step * FixedStepSeconds;
			if (bWalks)
			{
				Context.PlayerPos = FVector2D(FMath::Cos(Turn), FMath::Sin(Turn)) * 300.0;
				Context.PlayerYaw = Turn + UE_DOUBLE_HALF_PI;
			}
			if (bTurns)
			{
				TArray<FEnemy*, TInlineAllocator<32>> List;
				for (FEnemy& Enemy : Enemies)
				{
					List.Add(&Enemy);
				}
				AssignAttackTurns(List, Context, Rules.Tactics, Rng);
			}
			int32 AtOnce = 0;
			int32 Heavy = 0;
			for (FEnemy& Enemy : Enemies)
			{
				const bool bWas = Enemy.IsAttacking();
				FEnemyOutput Out;
				Events.Reset();
				Enemy.Step(FixedStepSeconds, Context, Rng, Step, Events, Out);
				Enemy.SetPosition(Enemy.GetPosition() + Enemy.GetVelocity() * FixedStepSeconds);
				Attacks += !bWas && Enemy.GetPhase() == EEnemyPhase::Windup ? 1 : 0;
				AtOnce += Enemy.IsAttacking() ? 1 : 0;
				Heavy += Enemy.IsAttacking() && Enemy.IsHeavy() ? 1 : 0;
			}
			Result.MostAtOnce = FMath::Max(Result.MostAtOnce, AtOnce);
			Result.MostHeavy = FMath::Max(Result.MostHeavy, Heavy);
		}
		Result.AttacksPerMinute = Attacks * 3600.0 / Steps;
		return Result;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacticsDataTest, "CenizaYLuz.Data.Enemies.TacticsFromBalance", TacticsDataFlags)
bool FTacticsDataTest::RunTest(const FString& Parameters)
{
	const FData Data = Read(*this);
	TestTrue(TEXT("Read with no trouble"), Data.bRead && Data.Errors.IsEmpty());
	const FEnemyTactics& T = Data.Rules.Tactics;
	TestTrue(TEXT("Valid"), IsEnemyTacticsValid(T));
	TestTrue(TEXT("Two at once, one of them heavy at most"), T.MaxAttackers == 2 && T.MaxHeavyAttackers == 1);
	TestEqual(TEXT("Waiting distance"), T.WaitDistance, 350.0, 1e-6);
	TestEqual(TEXT("Front"), T.PulseFrontFactor, 0.4, 1e-6);
	TestTrue(TEXT("Wave from 5.5 m, never nearer than its warning allows"), T.WaveMinDistance == 550.0 && T.WaveWindup >= 1.0);
	TestEqual(TEXT("Flank from 70 degrees"), T.FlankMinAngle, 1.22, 1e-6);
	TestEqual(TEXT("to 110"), T.FlankMaxAngle, 1.92, 1e-6);
	TestEqual(TEXT("Leap"), T.HopDistance, 300.0, 1e-6);

	TArray<FName> Required;
	CenizaEnemyData::GetRequiredRows(Required);
	TestTrue(TEXT("The rows are asked for"),
		Required.Contains(TEXT("Tactics.MaxAttackers")) && Required.Contains(TEXT("Coloso.WaveDamage")) &&
			Required.Contains(TEXT("Acechador.FlankMaxAngle")) && Required.Contains(TEXT("Tirador.HopCooldown")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacticsBadDataTest, "CenizaYLuz.Data.Enemies.BadTacticsKeepSafeValues", TacticsDataFlags)
bool FTacticsBadDataTest::RunTest(const FString& Parameters)
{
	const auto Row = [](float Value, float Min, float Max)
	{
		FCenizaBalanceRow Out;
		Out.Value = Value;
		Out.Min = Min;
		Out.Max = Max;
		return Out;
	};
	UDataTable* Table = NewObject<UDataTable>(GetTransientPackage());
	Table->RowStruct = FCenizaBalanceRow::StaticStruct();
	// Out of range, not a number, and a pair that makes no sense together.
	Table->AddRow(TEXT("Tactics.MaxAttackers"), Row(40.0f, 1.0f, 4.0f));
	Table->AddRow(TEXT("Tactics.MaxHeavyAttackers"), Row(1.0f, 1.0f, 2.0f));
	Table->AddRow(TEXT("Coloso.WaveRange"), Row(FMath::Sqrt(-1.0f), 550.0f, 3000.0f));
	Table->AddRow(TEXT("Acechador.FlankMinAngle"), Row(3.0f, 0.2f, 3.14f));
	Table->AddRow(TEXT("Acechador.FlankMaxAngle"), Row(1.0f, 0.2f, 3.14f));
	AddExpectedError(TEXT("Balance row"), EAutomationExpectedErrorFlags::Contains, 0);
	AddExpectedError(TEXT("The tactics of DT_Balance"), EAutomationExpectedErrorFlags::Contains, 1);

	FEnemyRules Rules;
	TArray<FString> Errors;
	TestFalse(TEXT("It reports the trouble"), CenizaEnemyData::LoadEnemyRules(Table, Rules, &Errors));
	TestTrue(TEXT("The limit of attackers stays"), Rules.Tactics.MaxAttackers == 2 && Rules.Tactics.MaxHeavyAttackers == 1);
	TestTrue(TEXT("And the tricks off"), Rules.Tactics.WaveRange == 0.0 && Rules.Tactics.FlankMaxAngle == 0.0);
	TestTrue(TEXT("A set the logic accepts"), IsEnemyTacticsValid(Rules.Tactics));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGroupPressureTest, "CenizaYLuz.Data.Enemies.GroupPressure", TacticsDataFlags)
bool FGroupPressureTest::RunTest(const FString& Parameters)
{
	const FData Data = Read(*this);
	if (!TestTrue(TEXT("The data can be read"), Data.bRead))
	{
		return false;
	}
	const TCHAR* Zone[] = {TEXT("Acechador"), TEXT("Brumilla"), TEXT("Brumilla")};
	const TCHAR* Crowd[] = {TEXT("Brumilla"), TEXT("Brumilla"), TEXT("Brumilla"), TEXT("Tirador")};
	const TCHAR* Last[] = {TEXT("Coloso"), TEXT("Acechador"), TEXT("Tirador"), TEXT("Brumilla"), TEXT("Brumilla"), TEXT("Brumilla")};
	const TConstArrayView<const TCHAR*> Groups[] = {Zone, Crowd, Last};
	const TCHAR* Names[] = {TEXT("Acechador and 2 Brumillas"), TEXT("3 Brumillas and Tirador"), TEXT("last wave of the arena")};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		for (const bool bWalks : {false, true})
		{
			const FPressure Before = Press(Data, Groups[Index], false, bWalks);
			const FPressure After = Press(Data, Groups[Index], true, bWalks);
			UE_LOG(LogCenizaPressureSim, Display,
				TEXT("Pressure, %s, player %s: %.1f attacks a minute with up to %d at once before; %.1f with up to %d (heavy %d) after."),
				Names[Index], bWalks ? TEXT("walking") : TEXT("standing"), Before.AttacksPerMinute, Before.MostAtOnce,
				After.AttacksPerMinute, After.MostAtOnce, After.MostHeavy);
			TestTrue(TEXT("Never more than two, never two heavy"), After.MostAtOnce <= 2 && After.MostHeavy <= 1);
			// A crowd that all attacked at once cannot keep its count with two turns: what is asked is an attack every two
			// seconds at the least.
			TestTrue(TEXT("The group does not turn passive"), After.AttacksPerMinute >= 30.0);
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
