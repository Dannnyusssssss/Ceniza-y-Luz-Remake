#include "CenizaCombatSubsystem.h"

#include "CenizaDummy.h"
#include "CenizaEnemyActor.h"
#include "CenizaEnemyData.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags BladeLineFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** A piece of the static world, by its centre and full size in cm (the engine's basic shapes are 100 cm). */
	AStaticMeshActor* BladeLinePiece(UWorld& World, const TCHAR* Shape, const FVector& Centre, const FVector& Size, double Pitch = 0.0)
	{
		AStaticMeshActor* Actor = World.SpawnActor<AStaticMeshActor>(Centre, FRotator(Pitch, 0.0, 0.0));
		Actor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Actor->GetStaticMeshComponent()->SetStaticMesh(
			LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
		Actor->GetStaticMeshComponent()->SetCollisionObjectType(ECC_WorldStatic);
		Actor->SetActorScale3D(Size / 100.0);
		return Actor;
	}

	/** A block standing on the flat floor. */
	AStaticMeshActor* BladeLineBlock(UWorld& World, double X, double Y, double SizeX, double SizeY, double Height)
	{
		return BladeLinePiece(World, TEXT("Cube"), FVector(X, Y, Height / 2.0), FVector(SizeX, SizeY, Height));
	}

	/** A world of its own for one test, with a floor. */
	struct FBladeLineWorld
	{
		FBladeLineWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false);
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			BladeLinePiece(*World, TEXT("Cube"), FVector(0.0, 0.0, -50.0), FVector(2000.0, 2000.0, 100.0));
			Combat = World->GetSubsystem<UCenizaCombatSubsystem>();
		}

		~FBladeLineWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		ACenizaDummy* SpawnDummy(const FVector& Feet)
		{
			ACenizaDummy* Dummy = World->SpawnActor<ACenizaDummy>(Feet, FRotator::ZeroRotator);
			Dummy->DispatchBeginPlay();
			return Dummy;
		}

		/** One swing from Feet toward +X. Returns how many targets it hurt. */
		int32 Swing(int32 SwingId, const FVector& Feet = FVector(0.0, 0.0, 2.0))
		{
			Ceniza::FComboStepParams Blow;
			Blow.Range = 190.0;
			Blow.HalfArc = 1.1;
			Blow.Damage = 1.0;
			Events.Reset();
			return Combat->ResolveSwing(Feet, 0.0, Blow, SwingId, SwingId, Events);
		}

		UWorld* World = nullptr;
		UCenizaCombatSubsystem* Combat = nullptr;
		TArray<Ceniza::FLogicEvent> Events;
	};
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBladeLineObstaclesTest, "CenizaYLuz.Game.BladeLine.WhatCovers", BladeLineFlags)
bool FBladeLineObstaclesTest::RunTest(const FString& Parameters)
{
	FBladeLineWorld Test;
	if (!TestNotNull(TEXT("The combat subsystem"), Test.Combat))
	{
		return false;
	}
	Test.SpawnDummy(FVector(160.0, 0.0, 0.0));
	TestEqual(TEXT("The dummy registered"), Test.Combat->GetDummyCount(), 1);

	int32 SwingId = 0;
	TestEqual(TEXT("Nothing in the way"), Test.Swing(++SwingId), 1);

	// Each obstacle stands alone between the two, and is taken away afterwards.
	const auto With = [this, &Test, &SwingId](const TCHAR* What, AStaticMeshActor* Obstacle, int32 Hurt)
	{
		TestEqual(What, Test.Swing(++SwingId), Hurt);
		Obstacle->Destroy();
	};
	UWorld& World = *Test.World;
	With(TEXT("A ruin wall covers"), BladeLineBlock(World, 80.0, 0.0, 30.0, 600.0, 220.0), 0);
	With(TEXT("A pillar covers"), BladeLineBlock(World, 80.0, 0.0, 30.0, 110.0, 175.0), 0);
	With(TEXT("A trunk covers"), BladeLinePiece(World, TEXT("Cylinder"), FVector(80.0, 0.0, 87.5), FVector(60.0, 60.0, 175.0)), 0);
	With(TEXT("A low obstacle does not"), BladeLineBlock(World, 80.0, 0.0, 60.0, 200.0, 110.0), 1);
	With(TEXT("A wall on one side does not"), BladeLineBlock(World, 80.0, 160.0, 30.0, 300.0, 220.0), 1);
	With(TEXT("Nor one over the centre and one side"), BladeLineBlock(World, 80.0, 140.0, 30.0, 290.0, 220.0), 1);
	With(TEXT("A wall behind the target does not"), BladeLineBlock(World, 300.0, 0.0, 30.0, 600.0, 220.0), 1);

	// A closed gate is a movable block of the static world; opened, it stops colliding.
	AStaticMeshActor* Gate = BladeLineBlock(World, 80.0, 0.0, 30.0, 480.0, 300.0);
	TestEqual(TEXT("A closed gate covers"), Test.Swing(++SwingId), 0);
	Gate->SetActorEnableCollision(false);
	TestEqual(TEXT("An open one does not"), Test.Swing(++SwingId), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBladeLineSlopeTest, "CenizaYLuz.Game.BladeLine.FollowsTheGround", BladeLineFlags)
bool FBladeLineSlopeTest::RunTest(const FString& Parameters)
{
	FBladeLineWorld Test;
	// A slope of 15 degrees rising from the attacker's feet, the dummy on it.
	const double Slope = FMath::Tan(FMath::DegreesToRadians(15.0));
	BladeLinePiece(*Test.World, TEXT("Cube"), FVector(300.0, 0.0, 300.0 * Slope - 10.0 / FMath::Cos(FMath::DegreesToRadians(15.0))),
		FVector(600.0 / FMath::Cos(FMath::DegreesToRadians(15.0)), 600.0, 20.0), 15.0);
	Test.SpawnDummy(FVector(160.0, 0.0, 160.0 * Slope));

	TestEqual(TEXT("A rise of the ground does not cover"), Test.Swing(1), 1);
	BladeLinePiece(*Test.World, TEXT("Cube"), FVector(80.0, 0.0, 80.0 * Slope + 90.0), FVector(30.0, 600.0, 180.0));
	TestEqual(TEXT("A wall standing on the slope does"), Test.Swing(2), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBladeLineEnemiesTest, "CenizaYLuz.Game.BladeLine.EnemiesAndTheirOneBlow", BladeLineFlags)
bool FBladeLineEnemiesTest::RunTest(const FString& Parameters)
{
	FCenizaArenaData Data;
	if (!TestTrue(TEXT("The enemy data loads"), CenizaEnemyData::LoadAll(Data) && !Data.Enemies.IsEmpty()))
	{
		return false;
	}
	FBladeLineWorld Test;
	const auto SpawnEnemy = [&Test, &Data](int32 Id, const FVector& Feet) -> ACenizaEnemy*
	{
		ACenizaEnemy* Enemy = Test.World->SpawnActor<ACenizaEnemy>(Feet, FRotator::ZeroRotator);
		if (!Enemy->Configure(Data.Enemies[0], Data.Rules, 0.1))
		{
			return nullptr;
		}
		// Roaming: it can be hit at once.
		Enemy->Activate(Id, Feet, UE_DOUBLE_PI, 1.0, true);
		Test.Combat->RegisterEnemy(Enemy);
		return Enemy;
	};

	// One enemy to the side in view, one ahead behind a wall.
	ACenizaEnemy* const Covered = SpawnEnemy(1, FVector(160.0, 0.0, 0.0));
	ACenizaEnemy* const InView = SpawnEnemy(2, FVector(70.0, 110.0, 0.0));
	if (!TestNotNull(TEXT("First enemy"), Covered) || !TestNotNull(TEXT("Second enemy"), InView))
	{
		return false;
	}
	const double Full = Covered->GetLogic().GetHealth();
	AStaticMeshActor* const Wall = BladeLineBlock(*Test.World, 90.0, -60.0, 20.0, 180.0, 220.0);

	TestEqual(TEXT("Only the one in view is hurt"), Test.Swing(1), 1);
	TestEqual(TEXT("The covered one is whole"), Covered->GetLogic().GetHealth(), Full);
	TestTrue(TEXT("The other is not"), InView->GetLogic().GetHealth() < Full);

	Wall->Destroy();
	TestEqual(TEXT("In view during the same swing: it takes its blow"), Test.Swing(1), 1);
	TestTrue(TEXT("Hurt now"), Covered->GetLogic().GetHealth() < Full);
	TestEqual(TEXT("And only once"), Test.Swing(1), 0);

	// Neither the target itself nor another body in between covers: they are not part of the static world.
	Test.SpawnDummy(FVector(90.0, 0.0, 0.0));
	TestEqual(TEXT("Two enemies, one behind a dummy, and the dummy"), Test.Swing(2), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBladeLineEnemyAttacksTest, "CenizaYLuz.Game.BladeLine.EnemyAttacksAreCoveredToo", BladeLineFlags)
bool FBladeLineEnemyAttacksTest::RunTest(const FString& Parameters)
{
	FCenizaArenaData Data;
	if (!TestTrue(TEXT("The enemy data loads"), CenizaEnemyData::LoadAll(Data)))
	{
		return false;
	}
	FBladeLineWorld Test;
	Ceniza::FEnemyContext Context;
	Context.PlayerPos = FVector2D(110.0, 0.0);
	Context.PlayerRadius = 40.0;
	int32 Id = 0;

	int32 MeleeKinds = 0;
	for (const FCenizaEnemyDef& Def : Data.Enemies)
	{
		if (Def.Params.Behavior == Ceniza::EEnemyBehavior::Shooter)
		{
			continue;
		}
		++MeleeKinds;
		const FString Kind = Def.Params.Name.ToString();
		ACenizaEnemy* const Enemy = Test.World->SpawnActor<ACenizaEnemy>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!TestTrue(Kind + TEXT(" is built"), Enemy->Configure(Def, Data.Rules, 0.1)))
		{
			return false;
		}

		// One whole attack with the body held in place, close enough to touch. Returns the steps in which it reached the player;
		// OpenAtHalf is taken out of the way halfway through the attack.
		const auto Attack = [&](AStaticMeshActor* OpenAtHalf = nullptr) -> int32
		{
			Enemy->Activate(++Id, FVector::ZeroVector, 0.0, 1.0, true);
			const FVector Place = Enemy->GetActorLocation();
			Ceniza::FRng Rng(7);
			Ceniza::FEnemyOutput Out;
			int32 Strikes = 0;
			int32 ActiveSteps = 0;
			for (int32 Step = 0; Step < 1200 && Enemy->GetLogic().GetPhase() != Ceniza::EEnemyPhase::Recover; ++Step)
			{
				Enemy->SetActorLocation(Place);
				if (Enemy->GetLogic().GetPhase() == Ceniza::EEnemyPhase::Active &&
					Enemy->GetLogic().GetPhaseTime() >= Def.Params.Active * 0.5 && OpenAtHalf)
				{
					OpenAtHalf->SetActorEnableCollision(false);
				}
				Test.Events.Reset();
				Enemy->StepLogic(Context, Rng, Step, Test.Events, Out);
				ActiveSteps += Enemy->GetLogic().GetPhase() == Ceniza::EEnemyPhase::Active ? 1 : 0;
				Strikes += Out.bStrike ? 1 : 0;
			}
			TestTrue(Kind + TEXT(" did attack"), ActiveSteps > 0);
			Enemy->Deactivate();
			return Strikes;
		};

		TestTrue(Kind + TEXT(": nothing in the way, it hurts"), Attack() > 0);

		AStaticMeshActor* const Wall = BladeLineBlock(*Test.World, 55.0, 0.0, 30.0, 600.0, 220.0);
		TestEqual(Kind + TEXT(": a wall covers the player"), Attack(), 0);
		Wall->Destroy();

		AStaticMeshActor* const Gate = BladeLineBlock(*Test.World, 55.0, 0.0, 30.0, 480.0, 300.0);
		TestEqual(Kind + TEXT(": a closed gate covers the player"), Attack(), 0);
		TestTrue(Kind + TEXT(": opened during the attack, it hurts"), Attack(Gate) > 0);
		TestTrue(Kind + TEXT(": an open gate does not cover"), Attack() > 0);
		Gate->Destroy();

		AStaticMeshActor* const Low = BladeLineBlock(*Test.World, 55.0, 0.0, 60.0, 200.0, 110.0);
		TestTrue(Kind + TEXT(": a low obstacle does not cover"), Attack() > 0);
		Low->Destroy();

		AStaticMeshActor* const Edge = BladeLineBlock(*Test.World, 55.0, 140.0, 30.0, 290.0, 220.0);
		TestTrue(Kind + TEXT(": half covered is not covered"), Attack() > 0);
		Edge->Destroy();
		Enemy->Destroy();
	}
	TestEqual(TEXT("Three kinds strike hand to hand"), MeleeKinds, 3);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
