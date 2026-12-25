#include "CenizaGroundTrace.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags GroundTraceFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** A block of the static world, given by its centre and full size in cm (the engine's cube is 100 cm). */
	void GroundTraceBlock(UWorld& World, const FVector& Centre, const FVector& Size, double Pitch = 0.0)
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		AStaticMeshActor* Actor = World.SpawnActor<AStaticMeshActor>(Centre, FRotator(Pitch, 0.0, 0.0));
		Actor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Actor->GetStaticMeshComponent()->SetStaticMesh(Cube);
		Actor->GetStaticMeshComponent()->SetCollisionObjectType(ECC_WorldStatic);
		Actor->SetActorScale3D(Size / 100.0);
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGroundTraceWorldTest, "CenizaYLuz.Game.GroundTrace.RealWorld", GroundTraceFlags)
bool FGroundTraceWorldTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);

	// A floor with a low rise between the two ends: two slabs tilted 8 degrees that meet 42 cm up.
	GroundTraceBlock(*World, FVector(0.0, 0.0, -50.0), FVector(3000.0, 600.0, 100.0));
	GroundTraceBlock(*World, FVector(-150.0, 0.0, 11.0), FVector(310.0, 600.0, 20.0), 8.0);
	GroundTraceBlock(*World, FVector(150.0, 0.0, 11.0), FVector(310.0, 600.0, 20.0), -8.0);

	FCenizaGroundTrace Trace;
	const FVector Feet(-600.0, 0.0, 2.0);
	const FVector2D Target(600.0, 0.0);
	TestFalse(TEXT("A rise of the ground is not a wall"), Trace.IsWallBetween(*World, Feet, Target, 36.0f, 50.0f, nullptr));
	double Z = 0.0;
	TestTrue(TEXT("The ground is found"), Trace.FindGround(*World, FVector2D(200.0, 0.0), 200.0, -200.0, Z));
	TestTrue(TEXT("On the rise, not under it"), Z > 10.0);

	// A wall taller than the line, standing on the far side of the rise.
	GroundTraceBlock(*World, FVector(450.0, 0.0, 90.0), FVector(60.0, 600.0, 180.0));
	TestTrue(TEXT("A wall behind the rise"), Trace.IsWallBetween(*World, Feet, Target, 36.0f, 50.0f, nullptr));
	TestTrue(TEXT("Under the wall the ground is still the floor"), Trace.FindGround(*World, FVector2D(450.0, 0.0), 60.0, -200.0, Z));
	TestTrue(TEXT("Not the top of the wall"), Z < 60.0);
	TestFalse(TEXT("Nothing before the wall"), Trace.IsWallBetween(*World, Feet, FVector2D(300.0, 0.0), 36.0f, 50.0f, nullptr));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
