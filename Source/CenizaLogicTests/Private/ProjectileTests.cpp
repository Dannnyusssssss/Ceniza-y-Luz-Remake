#include "CenizaFixedStep.h"
#include "CenizaProjectile.h"
#include "CenizaTestFlags.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	FProjectileSpawn Shot()
	{
		FProjectileSpawn S;
		S.Position = FVector2D::ZeroVector;
		S.Direction = FVector2D(1.0, 0.0);
		S.Speed = 550.0;
		S.Radius = 32.0;
		S.Lifetime = 4.0;
		S.Damage = 3.0;
		S.SourceId = 4;
		return S;
	}

	FProjectileTarget Player(const FVector2D& Position, bool bInvulnerable = false)
	{
		FProjectileTarget T;
		T.Position = Position;
		T.Radius = 40.0;
		T.bInvulnerable = bInvulnerable;
		return T;
	}

	/** Steps the field until a contact appears or Max steps pass; returns the steps taken. */
	int32 FlyUntilContact(FProjectileField& Field, const FProjectileTarget& Target, TArray<FProjectileContact>& Contacts, int32 Max = 600)
	{
		int32 Steps = 0;
		while (Contacts.IsEmpty() && Steps < Max)
		{
			Field.Advance(FixedStepSeconds, Target, Contacts);
			++Steps;
		}
		return Steps;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProjectileStraightTest, "CenizaYLuz.Logic.Projectile.FliesStraight", CENIZA_LOGIC_TEST_FLAGS)
bool FProjectileStraightTest::RunTest(const FString& Parameters)
{
	FProjectileField Field;
	FProjectileSpawn Diagonal = Shot();
	Diagonal.Direction = FVector2D(3.0, 4.0);
	const int32 Id = Field.Spawn(Diagonal);
	TestTrue(TEXT("It was created"), Id != INDEX_NONE);
	TestEqual(TEXT("One projectile"), Field.Num(), 1);

	// The player moves around: the projectile does not follow.
	TArray<FProjectileContact> Contacts;
	for (int32 Step = 0; Step < 60; ++Step)
	{
		Field.Advance(FixedStepSeconds, Player(FVector2D(-2000.0, 100.0 * Step)), Contacts);
	}
	const FProjectile& P = Field.GetProjectiles()[0];
	TestEqual(TEXT("One second at 550 cm/s along (0.6, 0.8): X"), P.Position.X, 330.0, 1e-6);
	TestEqual(TEXT("Y"), P.Position.Y, 440.0, 1e-6);
	TestEqual(TEXT("The direction never changed (no homing)"), P.Velocity.GetSafeNormal().X, 0.6, 1e-9);
	TestEqual(TEXT("It is as slow as its speed says"), P.Velocity.Size(), 550.0, 1e-6);
	TestEqual(TEXT("It did not touch anyone"), Contacts.Num(), 0);
	TestEqual(TEXT("The damage and the source stay on it"), P.SourceId, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProjectileExpireTest, "CenizaYLuz.Logic.Projectile.Expires", CENIZA_LOGIC_TEST_FLAGS)
bool FProjectileExpireTest::RunTest(const FString& Parameters)
{
	FProjectileField Field;
	Field.Spawn(Shot());
	TArray<FProjectileContact> Contacts;
	const FProjectileTarget Far = Player(FVector2D(0.0, 9000.0));
	for (int32 Step = 0; Step < 235; ++Step)
	{
		Field.Advance(FixedStepSeconds, Far, Contacts);
	}
	TestEqual(TEXT("Still flying just before 4 s"), Field.Num(), 1);
	for (int32 Step = 0; Step < 8; ++Step)
	{
		Field.Advance(FixedStepSeconds, Far, Contacts);
	}
	TestEqual(TEXT("Gone after its lifetime"), Field.Num(), 0);
	TestEqual(TEXT("Fading away is not a contact"), Contacts.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProjectileHitTest, "CenizaYLuz.Logic.Projectile.HitsPlayerOnce", CENIZA_LOGIC_TEST_FLAGS)
bool FProjectileHitTest::RunTest(const FString& Parameters)
{
	FProjectileField Field;
	Field.Spawn(Shot());
	FProjectileSpawn Second = Shot();
	Second.Position = FVector2D(0.0, 600.0);
	Field.Spawn(Second);
	TArray<FProjectileContact> Contacts;
	const int32 Steps = FlyUntilContact(Field, Player(FVector2D(500.0, 0.0)), Contacts);
	// Reaches at 500 - 72 = 428 cm: 47 steps of 9.17 cm.
	TestTrue(TEXT("It touches when the circles overlap"), Steps >= 46 && Steps <= 48);
	TestEqual(TEXT("One contact"), Contacts.Num(), 1);
	TestEqual(TEXT("With the damage"), Contacts[0].Damage, 3.0);
	TestEqual(TEXT("And the source"), Contacts[0].SourceId, 4);
	TestTrue(TEXT("Where it was (to push the player away)"), Contacts[0].Position.X > 420.0 && Contacts[0].Position.X < 440.0);
	TestEqual(TEXT("The one that hit is used up; the other flies on"), Field.Num(), 1);

	Contacts.Reset();
	Field.Advance(FixedStepSeconds, Player(FVector2D(500.0, 0.0)), Contacts);
	TestEqual(TEXT("No second contact from the same projectile"), Contacts.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FProjectileInvulnerableTest, "CenizaYLuz.Logic.Projectile.PassesThroughInvulnerable", CENIZA_LOGIC_TEST_FLAGS)
bool FProjectileInvulnerableTest::RunTest(const FString& Parameters)
{
	FProjectileField Field;
	Field.Spawn(Shot());
	TArray<FProjectileContact> Contacts;
	const FVector2D PlayerPos(300.0, 0.0);
	// The player rolls through it: invulnerable all along.
	for (int32 Step = 0; Step < 50; ++Step)
	{
		Field.Advance(FixedStepSeconds, Player(PlayerPos, true), Contacts);
	}
	TestEqual(TEXT("An invulnerable player is not touched"), Contacts.Num(), 0);
	TestEqual(TEXT("The projectile keeps flying"), Field.Num(), 1);
	TestTrue(TEXT("It went past the player"), Field.GetProjectiles()[0].Position.X > 400.0);

	// A projectile that is still overlapping when the protection ends does hit.
	FProjectileField Overlap;
	Overlap.Spawn(Shot());
	for (int32 Step = 0; Step < 30; ++Step)
	{
		Overlap.Advance(FixedStepSeconds, Player(FVector2D(300.0, 0.0), true), Contacts);
	}
	TestEqual(TEXT("Still nothing while protected"), Contacts.Num(), 0);
	Overlap.Advance(FixedStepSeconds, Player(FVector2D(300.0, 0.0), false), Contacts);
	TestEqual(TEXT("The first step without protection counts"), Contacts.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProjectileLimitsTest, "CenizaYLuz.Logic.Projectile.CapacityAndInvalid", CENIZA_LOGIC_TEST_FLAGS)
bool FProjectileLimitsTest::RunTest(const FString& Parameters)
{
	FProjectileField Field;
	int32 Last = INDEX_NONE;
	for (int32 Index = 0; Index < MaxLiveProjectiles; ++Index)
	{
		Last = Field.Spawn(Shot());
		TestTrue(TEXT("Accepted while there is room"), Last != INDEX_NONE);
	}
	TestEqual(TEXT("A full field refuses more"), Field.Spawn(Shot()), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("It holds the limit"), Field.Num(), MaxLiveProjectiles);

	// A wall in the engine removes one.
	TestTrue(TEXT("Removed by id"), Field.Remove(Last));
	TestFalse(TEXT("Not twice"), Field.Remove(Last));
	TestEqual(TEXT("One less"), Field.Num(), MaxLiveProjectiles - 1);
	TestTrue(TEXT("Room again"), Field.Spawn(Shot()) != INDEX_NONE);
	Field.Clear();
	TestEqual(TEXT("Cleared"), Field.Num(), 0);

	FProjectileSpawn NoDirection = Shot();
	NoDirection.Direction = FVector2D::ZeroVector;
	TestEqual(TEXT("No direction: refused"), Field.Spawn(NoDirection), static_cast<int32>(INDEX_NONE));
	FProjectileSpawn NoSpeed = Shot();
	NoSpeed.Speed = 0.0;
	TestEqual(TEXT("No speed: refused"), Field.Spawn(NoSpeed), static_cast<int32>(INDEX_NONE));
	FProjectileSpawn NoLife = Shot();
	NoLife.Lifetime = -1.0;
	TestEqual(TEXT("No life: refused"), Field.Spawn(NoLife), static_cast<int32>(INDEX_NONE));
	FProjectileSpawn NotANumber = Shot();
	NotANumber.Position.X = std::numeric_limits<double>::quiet_NaN();
	TestEqual(TEXT("Not a number: refused"), Field.Spawn(NotANumber), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("Nothing got in"), Field.Num(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
