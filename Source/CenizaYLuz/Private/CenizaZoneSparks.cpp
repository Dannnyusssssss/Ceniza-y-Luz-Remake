#include "CenizaZoneSubsystem.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaCombatSubsystem.h"
#include "CenizaEnemyActor.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaProgress.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaSparks, Log, All);

using namespace Ceniza;

/* The sparks the enemies drop: the rules are Ceniza::FSparkField; here they are drawn and collected. */

namespace
{
	const TCHAR* const SparkMeshPath = TEXT("/Game/Props/Lumbre/SM_Spark.SM_Spark");
	/** Seed of the scatter: the same fight drops them the same way. */
	constexpr uint64 SparkSeed = 20261222;
	/** How high a spark floats over the ground, and how high it hops as it drops (not with "Reduce motion"). */
	constexpr double SparkFloat = 25.0;
	constexpr double SparkHop = 70.0;
	/** Reach of the trace that finds the ground under a spark, above and below the character's feet. */
	constexpr double SparkTraceReach = 600.0;
} // namespace

void UCenizaZoneSubsystem::StartSparks()
{
	Sparks.Reset();
	Stepper.Reset();
	Rng = FRng(SparkSeed);
	SparkCarry = 0.0;
	if (UCenizaCombatSubsystem* Combat = GetWorld()->GetSubsystem<UCenizaCombatSubsystem>())
	{
		SparksHandle = Combat->OnSparksDropped.AddUObject(this, &UCenizaZoneSubsystem::ScatterSparks);
	}
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, SparkMeshPath);
	if (!Mesh)
	{
		UE_LOG(LogCenizaSparks, Warning, TEXT("The spark's mesh was not found (%s): sparks are not drawn."), SparkMeshPath);
		return;
	}
	// All of them now, so nothing is created while fighting.
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SparkActors.Reserve(FSparkField::MaxSparks);
	for (int32 Index = 0; Index < FSparkField::MaxSparks; ++Index)
	{
		AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(FVector::ZeroVector, FRotator::ZeroRotator, Parameters);
		if (!Actor)
		{
			break;
		}
		Actor->SetMobility(EComponentMobility::Movable);
		Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
		Actor->GetStaticMeshComponent()->SetCastShadow(false);
		Actor->SetActorEnableCollision(false);
		Actor->SetActorHiddenInGame(true);
		SparkActors.Add(Actor);
	}
}

void UCenizaZoneSubsystem::ScatterSparks(int32 EnemyId, int32 Count)
{
	const ACenizaEnemy* Enemy = Enemies ? Enemies->FindEnemy(EnemyId) : nullptr;
	if (Phase != EPhase::Running || !Enemy)
	{
		return;
	}
	const FVector Location = Enemy->GetActorLocation();
	const int32 Dropped = ScaleSparkDrop(Adventure->GetProgress(), *Catalog, Count, SparkCarry);
	Sparks.Burst(FVector2D(Location.X, Location.Y), Dropped, Catalog->Sparks, Rng);
}

void UCenizaZoneSubsystem::AdvanceSparks(double DeltaSeconds)
{
	const ACenizaPlayerCharacter* Character = Hero.Get();
	const FFixedStepResult Result = Stepper.Advance(DeltaSeconds);
	const FVector Location = Character->GetActorLocation();
	int32 Collected = 0;
	for (int32 Step = 0; Step < Result.Steps; ++Step)
	{
		Collected += Sparks.Advance(FixedStepSeconds, FVector2D(Location.X, Location.Y), !Character->IsDefeated(), Catalog->Sparks);
	}
	if (Collected > 0)
	{
		AddSparks(Adventure->GetProgress(), *Catalog, Collected);
	}
	ShowSparks();
}

void UCenizaZoneSubsystem::ShowSparks()
{
	const ACenizaPlayerCharacter* Character = Hero.Get();
	const TConstArrayView<FSpark> List = Sparks.GetSparks();
	const bool bStill = IsReduceMotion();
	const double Feet = Character ? Character->GetActorLocation().Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0;
	for (int32 Index = 0; Index < SparkActors.Num(); ++Index)
	{
		AActor* Actor = SparkActors[Index];
		if (!Actor)
		{
			continue;
		}
		if (Index >= List.Num())
		{
			Actor->SetActorHiddenInGame(true);
			continue;
		}
		const FSpark& Spark = List[Index];
		const FVector2D At = Spark.Position;
		FHitResult Hit;
		const bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, FVector(At.X, At.Y, Feet + SparkTraceReach),
			FVector(At.X, At.Y, Feet - SparkTraceReach), FCollisionObjectQueryParams(ECC_WorldStatic));
		double Height = (bHit ? Hit.ImpactPoint.Z : Feet) + SparkFloat;
		const double Settle = Catalog->Sparks.SettleTime;
		if (!bStill && Settle > 0.0 && Spark.Age < Settle)
		{
			const double T = Spark.Age / Settle;
			Height += SparkHop * 4.0 * T * (1.0 - T);
		}
		Actor->SetActorLocation(FVector(At.X, At.Y, Height));
		Actor->SetActorHiddenInGame(false);
	}
}

void UCenizaZoneSubsystem::ClearSparks()
{
	Sparks.Reset();
	ShowSparks();
}
