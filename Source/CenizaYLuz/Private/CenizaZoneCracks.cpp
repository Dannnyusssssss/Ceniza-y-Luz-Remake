#include "CenizaZoneSubsystem.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaCracks, Log, All);

using namespace Ceniza;

/*
 * The ground that is not there and what gets across it: cracks and deep water are shut to the walk and send back whoever
 * ends up inside; the sweep tells the Dash where the world of the engine stops it.
 */

namespace
{
	/** How many things already touched and left behind a Dash sweep passes before it gives up. */
	constexpr int32 MaxSweepRetries = 4;
} // namespace

double UCenizaZoneSubsystem::GroundHeight(const FVector2D& At, double ReferenceZ)
{
	/** How far above and below the reference the ground is looked for. */
	constexpr double Above = 200.0;
	constexpr double Below = 600.0;
	double Ground = ReferenceZ;
	const bool bFound = GetWorld() && GroundTrace.FindGround(*GetWorld(), At, ReferenceZ + Above, ReferenceZ - Below, Ground);
	return bFound ? Ground : ReferenceZ;
}

FVector2D UCenizaZoneSubsystem::FilterWalk(const FVector2D& Position, const FVector2D& Velocity) const
{
	return Phase == EPhase::Running ? Abilities.FilterWalk(Position, Velocity, FixedStepSeconds) : Velocity;
}

bool UCenizaZoneSubsystem::GuardCrack(const FVector2D& Position, FVector2D& OutReturn)
{
	if (Phase != EPhase::Running)
	{
		return false;
	}
	const FTransform* Entry = Entries.Find(Adventure->GetProgress().Place.Entry);
	const FVector2D Fallback = Entry ? FVector2D(Entry->GetLocation()) : Position;
	if (!Abilities.GuardCrack(Position, Fallback, OutReturn))
	{
		return false;
	}
	UE_LOG(LogCenizaCracks, Log, TEXT("Over a crack at (%.0f,%.0f): back to the edge at (%.0f,%.0f)."), Position.X, Position.Y, OutReturn.X,
		OutReturn.Y);
	Say(TEXT("World.CrackReturn"));
	return true;
}

double UCenizaZoneSubsystem::SweepDash(const FVector2D& From, const FVector2D& Direction, double Distance)
{
	const ACenizaPlayerCharacter* Character = Hero.Get();
	if (!Character)
	{
		return 0.0;
	}
	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	// Raised by a step, so small rises and steps of the ground do not stop it, as they do not stop the walk.
	const float Step = Character->GetCharacterMovement()->MaxStepHeight;
	const float Radius = Capsule->GetScaledCapsuleRadius() - static_cast<float>(DashWallSkin);
	const float HalfHeight = FMath::Max(Capsule->GetScaledCapsuleHalfHeight() - Step * 0.5f, Radius);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	const double Z = Character->GetActorLocation().Z + Step * 0.5;
	const FVector Start(From.X, From.Y, Z);
	const FVector End = Start + FVector(Direction.X, Direction.Y, 0.0) * Distance;

	FCollisionQueryParams Query(SCENE_QUERY_STAT(CenizaDash), false, Character);
	// Cracks are crossed and crystal is broken: neither stops it (the rules see to both).
	for (const TWeakObjectPtr<AActor>& Crack : CrackActors)
	{
		Query.AddIgnoredActor(Crack.Get());
	}
	for (const FDashBarrier& Barrier : Abilities.GetObstacles().Barriers)
	{
		const AActor* Gate = Gates.FindRef(Barrier.Id).Get();
		if (Gate)
		{
			TArray<AActor*> Attached;
			Gate->GetAttachedActors(Attached, true, true);
			Query.AddIgnoredActor(Gate);
			for (const AActor* Part : Attached)
			{
				Query.AddIgnoredActor(Part);
			}
		}
	}
	// Enemies are passed through.
	FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
	Responses.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);

	for (int32 Try = 0; Try <= MaxSweepRetries; ++Try)
	{
		FHitResult Hit;
		if (!GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Pawn, Shape, Query, Responses))
		{
			return Distance;
		}
		if (!Hit.bStartPenetrating)
		{
			return Hit.Distance;
		}
		// Already touching it: it only stops a Dash that goes into it.
		if (FVector2D::DotProduct(Direction, FVector2D(Hit.Normal.X, Hit.Normal.Y)) < 0.0 || !Hit.GetActor())
		{
			return 0.0;
		}
		Query.AddIgnoredActor(Hit.GetActor());
	}
	return 0.0;
}
