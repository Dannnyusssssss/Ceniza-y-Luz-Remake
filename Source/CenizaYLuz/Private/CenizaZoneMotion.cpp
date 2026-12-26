#include "CenizaZoneSubsystem.h"

#include "CenizaAdventureSubsystem.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"

/*
 * The pieces that move: the lid of a chest, a gate sinking into the ground, blocks and switch stones. They only slide,
 * with nothing that blinks, and with "Reduce motion" they are simply where they end up.
 */

namespace
{
	constexpr double LidSeconds = 0.5;
	/** The lid opens backwards past the vertical, so it stays open on its hinge. */
	constexpr double LidOpenPitch = 105.0;
	constexpr double GateSeconds = 1.2;
	/** Extra sinking of a gate, so no tip of its bars stays above the ground. */
	constexpr double GateSinkExtra = 60.0;
	const TCHAR* const LidMeshName = TEXT("SM_ChestLid");

	void Hide(AActor& Actor)
	{
		TArray<AActor*> Attached;
		Actor.GetAttachedActors(Attached, true, true);
		Actor.SetActorHiddenInGame(true);
		for (AActor* Part : Attached)
		{
			Part->SetActorHiddenInGame(true);
		}
	}
} // namespace

void UCenizaZoneSubsystem::OpenChestLid(AActor& Chest, bool bSlide)
{
	TArray<AActor*> Attached;
	Chest.GetAttachedActors(Attached);
	for (AActor* Part : Attached)
	{
		const UStaticMeshComponent* Mesh = Part->FindComponentByClass<UStaticMeshComponent>();
		if (Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName() == LidMeshName && Part->GetRootComponent())
		{
			USceneComponent& Lid = *Part->GetRootComponent();
			Slide(Lid, Lid.GetRelativeLocation(), FRotator(LidOpenPitch, 0.0, 0.0), bSlide ? LidSeconds : 0.0);
		}
	}
}

void UCenizaZoneSubsystem::OpenGate(FName Id, bool bSlide)
{
	const TWeakObjectPtr<AActor>* Found = Gates.Find(Id);
	AActor* Gate = Found ? Found->Get() : nullptr;
	if (!Gate || !Gate->GetRootComponent())
	{
		return;
	}
	// The way is clear at once (for the abilities and the cracks too); what is seen sinks after it.
	if (Catalog && Adventure)
	{
		Abilities.Refresh(*Catalog, Adventure->GetProgress());
	}
	TArray<AActor*> Attached;
	Gate->GetAttachedActors(Attached, true, true);
	Gate->SetActorEnableCollision(false);
	for (AActor* Part : Attached)
	{
		Part->SetActorEnableCollision(false);
	}
	if (!bSlide || IsReduceMotion())
	{
		Hide(*Gate);
		return;
	}
	const FVector Location = Gate->GetActorLocation();
	const FVector Down = Location - FVector(0.0, 0.0, Location.Z * 2.0 + GateSinkExtra);
	Slide(*Gate->GetRootComponent(), Down, Gate->GetActorRotation(), GateSeconds, true);
}

void UCenizaZoneSubsystem::Slide(
	USceneComponent& Target, const FVector& Location, const FRotator& Rotation, double Duration, bool bHideWhenDone)
{
	Tweens.RemoveAll([&Target](const FTween& Tween) { return Tween.Target.Get() == &Target; });
	if (Duration <= 0.0 || IsReduceMotion())
	{
		Target.SetRelativeLocationAndRotation(Location, Rotation);
		if (bHideWhenDone && Target.GetOwner())
		{
			Hide(*Target.GetOwner());
		}
		return;
	}
	FTween Tween;
	Tween.Target = &Target;
	Tween.FromLocation = Target.GetRelativeLocation();
	Tween.ToLocation = Location;
	Tween.FromRotation = Target.GetRelativeRotation();
	Tween.ToRotation = Rotation;
	Tween.Duration = Duration;
	Tween.bHideWhenDone = bHideWhenDone;
	Tweens.Add(Tween);
}

void UCenizaZoneSubsystem::AdvanceTweens(double DeltaSeconds)
{
	for (int32 Index = Tweens.Num() - 1; Index >= 0; --Index)
	{
		FTween& Tween = Tweens[Index];
		USceneComponent* Target = Tween.Target.Get();
		if (!Target)
		{
			Tweens.RemoveAtSwap(Index);
			continue;
		}
		Tween.Time += DeltaSeconds;
		const double Alpha = FMath::Clamp(Tween.Time / Tween.Duration, 0.0, 1.0);
		const double Eased = FMath::SmoothStep(0.0, 1.0, Alpha);
		const FRotator Turn(FMath::Lerp(Tween.FromRotation.Pitch, Tween.ToRotation.Pitch, Eased),
			FMath::Lerp(Tween.FromRotation.Yaw, Tween.ToRotation.Yaw, Eased),
			FMath::Lerp(Tween.FromRotation.Roll, Tween.ToRotation.Roll, Eased));
		Target->SetRelativeLocationAndRotation(FMath::Lerp(Tween.FromLocation, Tween.ToLocation, Eased), Turn);
		if (Alpha >= 1.0)
		{
			if (Tween.bHideWhenDone && Target->GetOwner())
			{
				Hide(*Target->GetOwner());
			}
			Tweens.RemoveAtSwap(Index);
		}
	}
}
