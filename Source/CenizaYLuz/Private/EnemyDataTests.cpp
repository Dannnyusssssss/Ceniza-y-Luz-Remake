#include "CenizaBalance.h"
#include "CenizaDataRows.h"
#include "CenizaEnemyData.h"
#include "Engine/DataTable.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableCore.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags EnemyDataFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const TCHAR* const KindNames[] = {TEXT("Brumilla"), TEXT("Acechador"), TEXT("Coloso"), TEXT("Tirador")};

	bool EnemyHasText(const UStringTable* Table, const FName Key)
	{
		FString Source;
		return Table && Table->GetStringTable()->GetSourceString(FTextKey(Key.ToString()), Source) && !Source.IsEmpty();
	}

	/** A valid Charger row (the Brumilla of the data), to break one field at a time. */
	FCenizaEnemyRow GoodChargerRow()
	{
		FCenizaEnemyRow Row;
		Row.NameKey = TEXT("Enemy.Test.Name");
		Row.Behavior = TEXT("Charger");
		Row.MaxHealth = 20.0f;
		Row.Radius = 45.0f;
		Row.Speed = 220.0f;
		Row.DetectRange = 1100.0f;
		Row.AttackRange = 170.0f;
		Row.Windup = 0.55f;
		Row.Active = 0.3f;
		Row.Recover = 0.8f;
		Row.Damage = 2;
		Row.HitRadius = 75.0f;
		Row.SparksMin = 2;
		Row.SparksMax = 3;
		Row.LungeSpeed = 600.0f;
		Row.BodyColor = TEXT("#4b3d6e");
		Row.AccentColor = TEXT("#7d6aa8");
		Row.GlowColor = TEXT("#ffc857");
		return Row;
	}

	struct FEnemyColumn
	{
		const TCHAR* Name;
		FFieldClass* Type;
	};

	void CheckEnemyColumns(FAutomationTestBase& Test, const UScriptStruct* Struct, const TArray<FEnemyColumn>& Columns)
	{
		int32 PropertyCount = 0;
		for (TFieldIterator<FProperty> It(Struct, EFieldIteratorFlags::ExcludeSuper); It; ++It)
		{
			++PropertyCount;
		}
		Test.TestEqual(*FString::Printf(TEXT("%s: number of columns"), *Struct->GetName()), PropertyCount, Columns.Num());
		for (const FEnemyColumn& Column : Columns)
		{
			const FProperty* Property = Struct->FindPropertyByName(Column.Name);
			if (Test.TestNotNull(*FString::Printf(TEXT("%s: column %s exists"), *Struct->GetName(), Column.Name), Property))
			{
				Test.TestTrue(*FString::Printf(TEXT("%s: column %s has the expected type"), *Struct->GetName(), Column.Name),
					Property->GetClass() == Column.Type);
			}
		}
	}

	FCenizaBalanceRow BalanceRow(float Value, float Min, float Max)
	{
		FCenizaBalanceRow Row;
		Row.Value = Value;
		Row.Min = Min;
		Row.Max = Max;
		return Row;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyRowColumnsTest, "CenizaYLuz.Data.Rows.EnemyAndWaveColumns", EnemyDataFlags)
bool FEnemyRowColumnsTest::RunTest(const FString& Parameters)
{
	FFieldClass* const Name = FNameProperty::StaticClass();
	FFieldClass* const Float = FFloatProperty::StaticClass();
	FFieldClass* const Int = FIntProperty::StaticClass();
	FFieldClass* const Str = FStrProperty::StaticClass();
	CheckEnemyColumns(*this, FCenizaEnemyRow::StaticStruct(),
		{{TEXT("NameKey"), Name}, {TEXT("Behavior"), Name}, {TEXT("MaxHealth"), Float}, {TEXT("Radius"), Float}, {TEXT("Speed"), Float},
			{TEXT("DetectRange"), Float}, {TEXT("AttackRange"), Float}, {TEXT("Windup"), Float}, {TEXT("Active"), Float},
			{TEXT("ImpactDelay"), Float}, {TEXT("Recover"), Float}, {TEXT("Damage"), Int}, {TEXT("HitRadius"), Float},
			{TEXT("Staggerable"), FBoolProperty::StaticClass()}, {TEXT("KnockbackTaken"), Float}, {TEXT("SparksMin"), Int},
			{TEXT("SparksMax"), Int}, {TEXT("LungeSpeed"), Float}, {TEXT("CircleRadius"), Float}, {TEXT("CircleTimeMin"), Float},
			{TEXT("CircleTimeMax"), Float}, {TEXT("DashSpeed"), Float}, {TEXT("SlamReach"), Float}, {TEXT("PreferredRangeMin"), Float},
			{TEXT("PreferredRangeMax"), Float}, {TEXT("ProjectileSpeed"), Float}, {TEXT("ProjectileRadius"), Float},
			{TEXT("ProjectileLifetime"), Float}, {TEXT("BodyColor"), Str}, {TEXT("AccentColor"), Str}, {TEXT("GlowColor"), Str}});
	CheckEnemyColumns(*this, FCenizaWaveRow::StaticStruct(), {{TEXT("Wave"), Int}, {TEXT("Kind"), Name}, {TEXT("Count"), Int}});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyDataContentTest, "CenizaYLuz.Data.Enemies.Content", EnemyDataFlags)
bool FEnemyDataContentTest::RunTest(const FString& Parameters)
{
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, CenizaEnemyData::EnemiesTablePath);
	const UStringTable* Texts = LoadObject<UStringTable>(nullptr, TEXT("/Game/Data/ST_Texts.ST_Texts"));
	if (!TestNotNull(TEXT("DT_Enemies loads"), Table) || !TestNotNull(TEXT("ST_Texts loads"), Texts))
	{
		return false;
	}
	TestTrue(TEXT("DT_Enemies uses FCenizaEnemyRow"), Table->GetRowStruct() == FCenizaEnemyRow::StaticStruct());
	TestEqual(TEXT("Four kinds of enemy"), Table->GetRowMap().Num(), 4);

	// Every row passes the same check the game runs, and none is left out.
	TArray<FCenizaEnemyDef> Defs;
	TArray<FString> Errors;
	TestEqual(TEXT("Every row is valid"), CenizaEnemyData::LoadEnemies(Table, Defs, &Errors), Table->GetRowMap().Num());
	for (const FString& Error : Errors)
	{
		AddError(Error);
	}

	for (const TCHAR* Kind : KindNames)
	{
		const FCenizaEnemyRow* Row = Table->FindRow<FCenizaEnemyRow>(Kind, TEXT("EnemyData"));
		if (!TestNotNull(FString::Printf(TEXT("%s exists"), Kind), Row))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s: its name is in the texts"), Kind), EnemyHasText(Texts, Row->NameKey));
		FCenizaEnemyDef Def;
		FString Error;
		if (TestTrue(FString::Printf(TEXT("%s converts"), Kind), CenizaEnemyData::ConvertEnemyRow(FName(Kind), *Row, Def, Error)))
		{
			TestEqual(FString::Printf(TEXT("%s: the logic name is the row name"), Kind), Def.Params.Name, FName(Kind));
			TestTrue(FString::Printf(TEXT("%s: Active is shorter than the whole attack"), Kind),
				Def.Params.Active <= Def.Params.Active + Def.Params.Recover);
			TestTrue(FString::Printf(TEXT("%s: a body wider than a hand"), Kind), Def.Params.Radius >= 20.0);
		}
	}

	// The behaviors the four kinds stand for.
	const TPair<const TCHAR*, Ceniza::EEnemyBehavior> Expected[] = {{TEXT("Brumilla"), Ceniza::EEnemyBehavior::Charger},
		{TEXT("Acechador"), Ceniza::EEnemyBehavior::Circler}, {TEXT("Coloso"), Ceniza::EEnemyBehavior::Brute},
		{TEXT("Tirador"), Ceniza::EEnemyBehavior::Shooter}};
	for (const TPair<const TCHAR*, Ceniza::EEnemyBehavior>& Pair : Expected)
	{
		const FCenizaEnemyDef* Def = Defs.FindByPredicate([&Pair](const FCenizaEnemyDef& D) { return D.Params.Name == FName(Pair.Key); });
		if (TestNotNull(FString::Printf(TEXT("%s was loaded"), Pair.Key), Def))
		{
			TestTrue(FString::Printf(TEXT("%s has its behavior"), Pair.Key), Def->Params.Behavior == Pair.Value);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyRowValidationTest, "CenizaYLuz.Data.Enemies.RejectsBadRows", EnemyDataFlags)
bool FEnemyRowValidationTest::RunTest(const FString& Parameters)
{
	FCenizaEnemyDef Def;
	FString Error;
	TestTrue(TEXT("The good row converts"), CenizaEnemyData::ConvertEnemyRow(TEXT("Good"), GoodChargerRow(), Def, Error));
	TestEqual(TEXT("With its colour"), Def.GlowColor.R > 0.5f, true);

	FCenizaEnemyRow Bad = GoodChargerRow();
	Bad.Behavior = TEXT("Flyer");
	TestFalse(TEXT("A behavior that does not exist"), CenizaEnemyData::ConvertEnemyRow(TEXT("Bad"), Bad, Def, Error));
	TestTrue(TEXT("The error names the enemy"), Error.Contains(TEXT("Bad")));

	Bad = GoodChargerRow();
	Bad.Behavior = TEXT("  shooter ");
	TestFalse(TEXT("A Shooter without projectile numbers"), CenizaEnemyData::ConvertEnemyRow(TEXT("Bad"), Bad, Def, Error));

	Bad = GoodChargerRow();
	Bad.Windup = -0.5f;
	TestFalse(TEXT("A negative warning"), CenizaEnemyData::ConvertEnemyRow(TEXT("Bad"), Bad, Def, Error));

	Bad = GoodChargerRow();
	Bad.MaxHealth = 0.0f;
	TestFalse(TEXT("Without health"), CenizaEnemyData::ConvertEnemyRow(TEXT("Bad"), Bad, Def, Error));

	Bad = GoodChargerRow();
	Bad.SparksMin = 5;
	Bad.SparksMax = 1;
	TestFalse(TEXT("Sparks range reversed"), CenizaEnemyData::ConvertEnemyRow(TEXT("Bad"), Bad, Def, Error));

	Bad = GoodChargerRow();
	Bad.BodyColor = TEXT("purple");
	TestFalse(TEXT("A colour that is not #RRGGBB"), CenizaEnemyData::ConvertEnemyRow(TEXT("Bad"), Bad, Def, Error));

	Bad = GoodChargerRow();
	Bad.NameKey = NAME_None;
	TestFalse(TEXT("Without a name key"), CenizaEnemyData::ConvertEnemyRow(TEXT("Bad"), Bad, Def, Error));

	FLinearColor Color;
	TestTrue(TEXT("#RRGGBB"), CenizaEnemyData::ParseHexColor(TEXT("#ff8a4c"), Color));
	TestFalse(TEXT("Without the hash"), CenizaEnemyData::ParseHexColor(TEXT("ff8a4c"), Color));
	TestFalse(TEXT("Not hex"), CenizaEnemyData::ParseHexColor(TEXT("#gg8a4c"), Color));
	TestFalse(TEXT("Too short"), CenizaEnemyData::ParseHexColor(TEXT("#fff"), Color));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWaveDataContentTest, "CenizaYLuz.Data.Waves.Content", EnemyDataFlags)
bool FWaveDataContentTest::RunTest(const FString& Parameters)
{
	const UDataTable* Waves = LoadObject<UDataTable>(nullptr, CenizaEnemyData::WavesTablePath);
	const UDataTable* Enemies = LoadObject<UDataTable>(nullptr, CenizaEnemyData::EnemiesTablePath);
	if (!TestNotNull(TEXT("DT_Waves loads"), Waves) || !TestNotNull(TEXT("DT_Enemies loads"), Enemies))
	{
		return false;
	}
	TestTrue(TEXT("DT_Waves uses FCenizaWaveRow"), Waves->GetRowStruct() == FCenizaWaveRow::StaticStruct());

	TArray<int32> Numbers;
	Waves->ForeachRow<FCenizaWaveRow>(TEXT("WaveData"),
		[this, Enemies, &Numbers](const FName& Name, const FCenizaWaveRow& Row)
		{
			TestNotNull(FString::Printf(TEXT("%s: the kind %s is an enemy"), *Name.ToString(), *Row.Kind.ToString()),
				Enemies->FindRow<FCenizaEnemyRow>(Row.Kind, TEXT("WaveData"), false));
			TestTrue(FString::Printf(TEXT("%s: the wave starts at 1"), *Name.ToString()), Row.Wave >= 1);
			TestTrue(FString::Printf(TEXT("%s: a sensible count"), *Name.ToString()), Row.Count >= 1 && Row.Count <= 20);
			Numbers.AddUnique(Row.Wave);
		});
	Numbers.Sort();
	TestEqual(TEXT("Six waves"), Numbers.Num(), 6);
	for (int32 Index = 0; Index < Numbers.Num(); ++Index)
	{
		TestEqual(TEXT("The waves are numbered 1, 2, 3... with no gaps"), Numbers[Index], Index + 1);
	}

	// What the game keeps is every row.
	TArray<FCenizaEnemyDef> Defs;
	CenizaEnemyData::LoadEnemies(Enemies, Defs);
	TArray<Ceniza::FWaveGroup> Groups;
	TestEqual(TEXT("Every group is kept"), CenizaEnemyData::LoadWaves(Waves, Defs, Groups), Waves->GetRowMap().Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWaveDataValidationTest, "CenizaYLuz.Data.Waves.RejectsBadRows", EnemyDataFlags)
bool FWaveDataValidationTest::RunTest(const FString& Parameters)
{
	TArray<FCenizaEnemyDef> Defs;
	FCenizaEnemyDef Brumilla;
	Brumilla.Params.Name = TEXT("Brumilla");
	Defs.Add(Brumilla);

	UDataTable* Table = NewObject<UDataTable>(GetTransientPackage());
	Table->RowStruct = FCenizaWaveRow::StaticStruct();
	auto AddRow = [Table](const TCHAR* Name, int32 Wave, const TCHAR* Kind, int32 Count)
	{
		FCenizaWaveRow Row;
		Row.Wave = Wave;
		Row.Kind = Kind;
		Row.Count = Count;
		Table->AddRow(Name, Row);
	};
	AddRow(TEXT("Good"), 1, TEXT("Brumilla"), 3);
	AddRow(TEXT("UnknownKind"), 1, TEXT("Dragon"), 1);
	AddRow(TEXT("ZeroCount"), 2, TEXT("Brumilla"), 0);
	AddRow(TEXT("NoWave"), 0, TEXT("Brumilla"), 1);
	AddRow(TEXT("Crowd"), 2, TEXT("Brumilla"), 500);

	AddExpectedError(TEXT("Wave group"), EAutomationExpectedErrorFlags::Contains, 4);
	TArray<Ceniza::FWaveGroup> Groups;
	TArray<FString> Errors;
	TestEqual(TEXT("Only the good row stays"), CenizaEnemyData::LoadWaves(Table, Defs, Groups, &Errors), 1);
	TestEqual(TEXT("Four problems reported"), Errors.Num(), 4);
	if (Groups.Num() == 1)
	{
		TestEqual(TEXT("Its count"), Groups[0].Count, 3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyRulesDataTest, "CenizaYLuz.Data.Enemies.RulesFromBalance", EnemyDataFlags)
bool FEnemyRulesDataTest::RunTest(const FString& Parameters)
{
	const UDataTable* Balance = LoadObject<UDataTable>(nullptr, CenizaBalance::BalanceTablePath);
	if (!TestNotNull(TEXT("DT_Balance loads"), Balance))
	{
		return false;
	}
	TArray<FName> Required;
	CenizaEnemyData::GetRequiredRows(Required);
	for (const FName& Row : Required)
	{
		TestNotNull(
			FString::Printf(TEXT("Balance has %s"), *Row.ToString()), Balance->FindRow<FCenizaBalanceRow>(Row, TEXT("EnemyData"), false));
	}

	TArray<FString> Errors;
	Ceniza::FEnemyRules Rules;
	TestTrue(TEXT("The enemy rules read cleanly"), CenizaEnemyData::LoadEnemyRules(Balance, Rules, &Errors));
	TestEqual(TEXT("Stagger"), Rules.Stagger, 0.35, 1e-6);
	TestEqual(TEXT("Approach stops at 0.8 of the range"), Rules.ApproachKeepFraction, 0.8, 1e-6);
	TestEqual(TEXT("Circle speed"), Rules.CircleSpeedFactor, 0.75, 1e-6);
	TestEqual(TEXT("Aim delay"), Rules.ShooterAimDelay, 0.4, 1e-6);
	TestEqual(TEXT("Muzzle gap"), Rules.MuzzleGap, 20.0, 1e-6);
	TestTrue(TEXT("The set is valid for the logic"), Ceniza::IsEnemyRulesValid(Rules));

	Ceniza::FArenaRules Arena;
	TestTrue(TEXT("The arena rules read cleanly"), CenizaEnemyData::LoadArenaRules(Balance, Arena, &Errors));
	TestEqual(TEXT("First wave after 2.5 s"), Arena.FirstDelay, 2.5, 1e-6);
	TestEqual(TEXT("Each lap 1.3 times tougher"), Arena.LoopHealthFactor, 1.3, 1e-6);
	TestEqual(TEXT("No spawn within 7 m"), Arena.MinSpawnDistance, 700.0, 1e-6);

	Ceniza::FLockParams Lock;
	TestTrue(TEXT("The lock-on numbers read cleanly"), CenizaEnemyData::LoadLockParams(Balance, Lock, &Errors));
	TestEqual(TEXT("Lock range"), Lock.Range, 1500.0, 1e-6);
	TestEqual(TEXT("Lose range"), Lock.LoseRange, 2000.0, 1e-6);

	double Distance = 0.0;
	TestTrue(TEXT("The dummy distance reads"), CenizaEnemyData::LoadDummyStartDistance(Balance, Distance));
	TestEqual(TEXT("350 cm"), Distance, 350.0, 1e-6);
	TestEqual(TEXT("No errors at all"), Errors.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyRulesBadDataTest, "CenizaYLuz.Data.Enemies.RulesKeepSafeValues", EnemyDataFlags)
bool FEnemyRulesBadDataTest::RunTest(const FString& Parameters)
{
	// A table with one number out of its range and the rest missing: the logic still gets a usable set (the defaults).
	UDataTable* Table = NewObject<UDataTable>(GetTransientPackage());
	Table->RowStruct = FCenizaBalanceRow::StaticStruct();
	Table->AddRow(TEXT("Enemy.TurnRate"), BalanceRow(900.0f, 1.0f, 40.0f));
	Table->AddRow(TEXT("Enemy.Stagger"), BalanceRow(0.5f, 0.0f, 2.0f));

	AddExpectedError(TEXT("Balance row"), EAutomationExpectedErrorFlags::Contains, 0);
	AddExpectedError(TEXT("DT_Balance is not available"), EAutomationExpectedErrorFlags::Contains, 0);
	TArray<FString> Errors;
	Ceniza::FEnemyRules Rules;
	TestFalse(TEXT("It reports the trouble"), CenizaEnemyData::LoadEnemyRules(Table, Rules, &Errors));
	TestTrue(TEXT("With a message for each"), Errors.Num() >= 2);
	TestTrue(TEXT("The set is still valid"), Ceniza::IsEnemyRulesValid(Rules));
	TestEqual(TEXT("The out-of-range number stays at its default"), Rules.TurnRate, Ceniza::FEnemyRules().TurnRate, 1e-9);
	TestEqual(TEXT("A good number is used"), Rules.Stagger, 0.5, 1e-6);

	Ceniza::FEnemyRules NoTable;
	TestFalse(TEXT("Without a table"), CenizaEnemyData::LoadEnemyRules(nullptr, NoTable, nullptr));
	TestTrue(TEXT("Still valid"), Ceniza::IsEnemyRulesValid(NoTable));
	double Distance = 0.0;
	TestFalse(TEXT("The dummy distance is missing"), CenizaEnemyData::LoadDummyStartDistance(Table, Distance));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
