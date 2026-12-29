#include "CenizaGeometry.h"
#include "CenizaShockwave.h"
#include "CenizaTestFlags.h"
#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

/* The stone wave along the ground: it hurts once, can be left or rolled through, and walls stop it. */

namespace
{
	struct FWaveRun
	{
		FShockwaveField Field;
		FProjectileTarget Target;
		TArray<FBox2D> Walls;
		TArray<FProjectileContact> Contacts;
		FDodgedAttacks Dodged;
		TArray<FShockwaveEnd> Ends;
		int32 Id = INDEX_NONE;

		explicit FWaveRun(const FVector2D& Player)
		{
			Target.Position = Player;
			Target.Radius = 40.0;
			FShockwaveSpawn Spawn;
			Spawn.Direction = FVector2D(1.0, 0.0);
			Spawn.Speed = 800.0;
			Spawn.Range = 1400.0;
			Spawn.HalfWidth = 70.0;
			Spawn.Damage = 4.0;
			Spawn.SourceId = 7;
			Spawn.Attack = 99;
			Id = Field.Spawn(Spawn);
		}

		void Tick(int32 Count)
		{
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Field.Advance(
					1.0 / 60.0, Target, [this](const FShockwave&, const FVector2D& From, const FVector2D& To)
					{ return IsLineBlocked(From, To, Walls); }, Contacts, &Dodged);
				Ends.Append(Field.GetEnded());
			}
		}
	};
} // namespace

CENIZA_WORLD_TEST(FShockwaveHitsOnceTest, "CenizaYLuz.Logic.Tactics.Wave.ReachesThePlayerAndHurtsOnce")
{
	FWaveRun Run(FVector2D(800.0, 0.0));
	Run.Tick(50);
	TestEqual(TEXT("Not there yet"), Run.Contacts.Num(), 0);
	Run.Tick(10);
	if (!TestEqual(TEXT("It arrives"), Run.Contacts.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("With its damage and who sent it"), Run.Contacts[0].Damage == 4.0 && Run.Contacts[0].SourceId == 7);
	TestTrue(TEXT("From beside the player"), Run.Contacts[0].Position.Equals(FVector2D(800.0, 0.0), 40.0));
	Run.Tick(10);
	TestEqual(TEXT("Only once"), Run.Contacts.Num(), 1);
	return true;
}

CENIZA_WORLD_TEST(FShockwaveSideTest, "CenizaYLuz.Logic.Tactics.Wave.SteppingAsideEscapesIt")
{
	FWaveRun Run(FVector2D(800.0, 111.0));
	Run.Tick(120);
	TestEqual(TEXT("Just outside its width"), Run.Contacts.Num(), 0);
	FWaveRun Edge(FVector2D(800.0, -109.0));
	Edge.Tick(120);
	TestEqual(TEXT("Just inside it"), Edge.Contacts.Num(), 1);
	FWaveRun Behind(FVector2D(-100.0, 0.0));
	Behind.Tick(120);
	TestEqual(TEXT("Behind the start nothing comes"), Behind.Contacts.Num(), 0);
	return true;
}

CENIZA_WORLD_TEST(FShockwaveWallTest, "CenizaYLuz.Logic.Tactics.Wave.StopsAtAWall")
{
	FWaveRun Run(FVector2D(900.0, 0.0));
	Run.Walls.Add(FBox2D(FVector2D(500.0, -300.0), FVector2D(540.0, 300.0)));
	Run.Tick(120);
	TestEqual(TEXT("The player behind is safe"), Run.Contacts.Num(), 0);
	TestEqual(TEXT("It is gone"), Run.Field.GetWaves().Num(), 0);
	if (!TestEqual(TEXT("One end"), Run.Ends.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("Stopped, short of the wall"), Run.Ends[0].bStopped && Run.Ends[0].Position.X <= 500.0 && Run.Ends[0].Position.X > 480.0);
	return true;
}

CENIZA_WORLD_TEST(FShockwaveCoverTest, "CenizaYLuz.Logic.Tactics.Wave.ThroughNoWallToTheSide")
{
	// A wall along the way: the wave runs on beside it but does not reach the player behind.
	FWaveRun Run(FVector2D(800.0, 100.0));
	Run.Walls.Add(FBox2D(FVector2D(600.0, 30.0), FVector2D(1000.0, 50.0)));
	Run.Tick(120);
	TestEqual(TEXT("Covered"), Run.Contacts.Num(), 0);
	TestTrue(TEXT("It ran its whole range"), Run.Ends.Num() == 1 && !Run.Ends[0].bStopped);
	return true;
}

CENIZA_WORLD_TEST(FShockwaveRangeTest, "CenizaYLuz.Logic.Tactics.Wave.EndsAtItsRange")
{
	FWaveRun Run(FVector2D(1600.0, 0.0));
	Run.Tick(104);
	TestEqual(TEXT("Still going"), Run.Field.GetWaves().Num(), 1);
	Run.Tick(2);
	TestEqual(TEXT("Gone after 1.75 s"), Run.Field.GetWaves().Num(), 0);
	TestTrue(TEXT("At its range"), Run.Ends.Num() == 1 && FMath::IsNearlyEqual(Run.Ends[0].Position.X, 1400.0, 1e-6));
	TestEqual(TEXT("A player beyond is not reached"), Run.Contacts.Num(), 0);
	return true;
}

CENIZA_WORLD_TEST(FShockwaveRollTest, "CenizaYLuz.Logic.Tactics.Wave.ARollCrossesItAndCountsAsDodged")
{
	FWaveRun Run(FVector2D(800.0, 0.0));
	Run.Target.bInvulnerable = true;
	Run.Target.bDodgeWindow = true;
	Run.Target.DodgeOrigin = FVector2D(800.0, 0.0);
	Run.Tick(120);
	TestEqual(TEXT("No harm"), Run.Contacts.Num(), 0);
	TestTrue(TEXT("Its attack is reported dodged, once"), Run.Dodged.Num() == 1 && Run.Dodged[0] == 99);
	// Rolling out of its way in time counts too: the start of the roll was on it.
	FWaveRun Away(FVector2D(800.0, 500.0));
	Away.Target.bDodgeWindow = true;
	Away.Target.DodgeOrigin = FVector2D(800.0, 0.0);
	Away.Tick(120);
	TestTrue(TEXT("Dodged from where the roll started"), Away.Contacts.IsEmpty() && Away.Dodged.Num() == 1);
	return true;
}

CENIZA_WORLD_TEST(FShockwaveInvalidTest, "CenizaYLuz.Logic.Tactics.Wave.BadOrTooManyAreRefused")
{
	FShockwaveField Field;
	TestEqual(TEXT("Empty"), Field.Spawn(FShockwaveSpawn()), static_cast<int32>(INDEX_NONE));
	FShockwaveSpawn Good;
	Good.Speed = 800.0;
	Good.Range = 1400.0;
	Good.HalfWidth = 70.0;
	FShockwaveSpawn NotFinite = Good;
	NotFinite.Speed = FMath::Sqrt(-1.0);
	TestEqual(TEXT("Not finite"), Field.Spawn(NotFinite), static_cast<int32>(INDEX_NONE));
	for (int32 Index = 0; Index < MaxLiveShockwaves; ++Index)
	{
		TestTrue(TEXT("Room"), Field.Spawn(Good) != INDEX_NONE);
	}
	TestEqual(TEXT("Full"), Field.Spawn(Good), static_cast<int32>(INDEX_NONE));
	Field.Clear();
	TestEqual(TEXT("Cleared"), Field.GetWaves().Num(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
