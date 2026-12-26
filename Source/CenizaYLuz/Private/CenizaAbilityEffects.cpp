#include "CenizaAbilityEffects.h"

#include "CenizaPulse.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaEffects, Log, All);

namespace
{
	const FName LitState(TEXT("Lit"));
	const FName UnlitState(TEXT("Unlit"));
	const FName WholeState(TEXT("Whole"));
	const FName ShardState(TEXT("Shard"));
	/** The hand the Pulse is cast with (the Blade stays in the other). */
	const FName CastHandSocket(TEXT("hand_l"));
	/** The parameter of M_CrystalShatter: 0 whole, 1 gone. */
	const FName DissolveParameter(TEXT("Dissolve"));

	/* Only the look of a broken barrier: how long its pieces take, how far they come apart, fall and turn. */
	constexpr double ShardSeconds = 1.1;
	constexpr double ShardSpread = 90.0;
	constexpr double ShardDrop = 120.0;
	constexpr double ShardSpinDegrees = 35.0;

	UNiagaraSystem* LoadEffect(const TCHAR* Name)
	{
		UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, *FString::Printf(TEXT("/Game/VFX/%s.%s"), Name, Name));
		if (!System)
		{
			UE_LOG(LogCenizaEffects, Warning, TEXT("The effect %s was not found: it is not seen."), Name);
		}
		return System;
	}

	void Show(const TArray<TWeakObjectPtr<AActor>>& Actors, bool bShow)
	{
		for (const TWeakObjectPtr<AActor>& Actor : Actors)
		{
			if (Actor.IsValid())
			{
				Actor->SetActorHiddenInGame(!bShow);
			}
		}
	}
} // namespace

void UCenizaAbilityEffects::Load(UWorld& World)
{
	OwnerWorld = &World;
	CastSystem = LoadEffect(TEXT("NS_PulseCast"));
	FlightSystem = LoadEffect(TEXT("NS_PulseFlight"));
	ImpactSystem = LoadEffect(TEXT("NS_PulseImpact"));
	TrailSystem = LoadEffect(TEXT("NS_DashTrail"));
	ReducedTrailSystem = LoadEffect(TEXT("NS_DashTrail_Reduced"));
	BreakSystem = LoadEffect(TEXT("NS_BarrierBreak"));
	ShotPool.Reset();
	ShotIds.Reset();
	for (int32 Index = 0; FlightSystem && Index < Ceniza::MaxPulseShots; ++Index)
	{
		UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			&World, FlightSystem, FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector, false, false);
		if (!Component)
		{
			break;
		}
		ShotPool.Add(Component);
		ShotIds.Add(0);
	}
}

void UCenizaAbilityEffects::Clear()
{
	for (UNiagaraComponent* Component : ShotPool)
	{
		if (Component)
		{
			Component->DestroyComponent();
		}
	}
	if (Trail)
	{
		Trail->DestroyComponent();
		Trail = nullptr;
	}
	ShotPool.Reset();
	ShotIds.Reset();
	Parts.Reset();
	LitNow.Reset();
	Shards.Reset();
	OwnerWorld.Reset();
}

void UCenizaAbilityEffects::AddPart(AActor& Actor)
{
	if (Actor.Tags.Num() < 3)
	{
		return;
	}
	const FName Id = Actor.Tags[1];
	const FName State = Actor.Tags[2];
	if (State == LitState)
	{
		Parts.FindOrAdd(Id).Lit.Add(&Actor);
	}
	else if (State == UnlitState)
	{
		Parts.FindOrAdd(Id).Unlit.Add(&Actor);
	}
	else if (State == WholeState)
	{
		Parts.FindOrAdd(Id).Whole.Add(&Actor);
	}
	else if (State == ShardState)
	{
		Parts.FindOrAdd(Id).Shards.Add(&Actor);
	}
}

void UCenizaAbilityEffects::SetLit(FName Id, bool bLit)
{
	if (bLit)
	{
		LitNow.Add(Id);
	}
	else
	{
		LitNow.Remove(Id);
	}
	if (const FParts* Found = Parts.Find(Id))
	{
		Show(Found->Lit, bLit);
		Show(Found->Unlit, !bLit);
	}
}

bool UCenizaAbilityEffects::IsLit(FName Id) const
{
	return LitNow.Contains(Id);
}

void UCenizaAbilityEffects::BreakBarrier(FName Id, const FVector& Centre, bool bStill)
{
	const FParts* Found = Parts.Find(Id);
	if (!Found)
	{
		return;
	}
	Show(Found->Whole, false);
	int32 Index = 0;
	for (const TWeakObjectPtr<AActor>& Weak : Found->Shards)
	{
		AActor* Actor = Weak.Get();
		if (!Actor)
		{
			continue;
		}
		Actor->SetActorHiddenInGame(false);
		FShard& Shard = Shards.AddDefaulted_GetRef();
		Shard.Actor = Actor;
		Shard.From = Actor->GetActorLocation();
		Shard.Turn = Actor->GetActorRotation();
		if (!bStill)
		{
			// Away from the middle of the barrier and down; each one turns its own way, the same every time.
			FVector Out = Shard.From - Centre;
			Out.Z = 0.0;
			Shard.Away = Out.GetSafeNormal() * ShardSpread - FVector(0.0, 0.0, ShardDrop);
			const double Side = Index % 2 == 0 ? 1.0 : -1.0;
			Shard.Spin = FRotator(ShardSpinDegrees * Side, 0.0, ShardSpinDegrees * (Index % 3 - 1));
		}
		++Index;
		TInlineComponentArray<UStaticMeshComponent*> Meshes(Actor);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				if (UMaterialInstanceDynamic* Material = Mesh->CreateAndSetMaterialInstanceDynamic(Slot))
				{
					Shard.Materials.Add(Material);
				}
			}
		}
	}
}

void UCenizaAbilityEffects::Advance(double DeltaSeconds)
{
	for (int32 Index = Shards.Num() - 1; Index >= 0; --Index)
	{
		FShard& Shard = Shards[Index];
		AActor* Actor = Shard.Actor.Get();
		if (!Actor)
		{
			Shards.RemoveAtSwap(Index);
			continue;
		}
		Shard.Time += DeltaSeconds;
		const double Alpha = FMath::Clamp(Shard.Time / ShardSeconds, 0.0, 1.0);
		if (!Shard.Away.IsZero())
		{
			Actor->SetActorLocationAndRotation(
				Shard.From + FVector(Shard.Away.X * Alpha, Shard.Away.Y * Alpha, Shard.Away.Z * Alpha * Alpha),
				Shard.Turn + Shard.Spin * Alpha);
		}
		for (const TWeakObjectPtr<UMaterialInstanceDynamic>& Material : Shard.Materials)
		{
			if (Material.IsValid())
			{
				Material->SetScalarParameterValue(DissolveParameter, static_cast<float>(Alpha));
			}
		}
		if (Alpha >= 1.0)
		{
			Actor->SetActorHiddenInGame(true);
			Shards.RemoveAtSwap(Index);
		}
	}
}

UNiagaraComponent* UCenizaAbilityEffects::Burst(UNiagaraSystem* System, const FVector& Where, const FRotator& Facing) const
{
	UWorld* World = OwnerWorld.Get();
	return World && System ? UNiagaraFunctionLibrary::SpawnSystemAtLocation(
								 World, System, Where, Facing, FVector::OneVector, true, true, ENCPoolMethod::AutoRelease)
						   : nullptr;
}

void UCenizaAbilityEffects::Cast(USceneComponent& Body, const FVector& Where, const FRotator& Facing) const
{
	if (CastSystem && Body.DoesSocketExist(CastHandSocket))
	{
		// Attached: the arm is still on its way out at the step that fires.
		if (UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAttached(
				CastSystem, &Body, CastHandSocket, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::SnapToTarget, true))
		{
			Component->SetUsingAbsoluteRotation(true);
			Component->SetUsingAbsoluteScale(true);
			Component->SetWorldRotation(Facing);
			return;
		}
	}
	Burst(CastSystem, Where, Facing);
}

void UCenizaAbilityEffects::Impact(const FVector& Where) const
{
	Burst(ImpactSystem, Where, FRotator::ZeroRotator);
}

void UCenizaAbilityEffects::Shatter(const FVector& Where, const FRotator& Facing) const
{
	Burst(BreakSystem, Where, Facing);
}

int32 UCenizaAbilityEffects::FindShot(int32 ShotId) const
{
	return ShotIds.IndexOfByKey(ShotId);
}

void UCenizaAbilityEffects::ShowShot(int32 ShotId, const FVector& Where)
{
	int32 Index = FindShot(ShotId);
	const bool bNew = Index == INDEX_NONE;
	if (bNew)
	{
		Index = FindShot(0);
	}
	if (Index == INDEX_NONE || !ShotPool[Index])
	{
		return;
	}
	ShotPool[Index]->SetWorldLocation(Where);
	if (bNew)
	{
		ShotIds[Index] = ShotId;
		ShotPool[Index]->Activate(true);
	}
}

void UCenizaAbilityEffects::EndShot(int32 ShotId, const FVector& Where)
{
	const int32 Index = FindShot(ShotId);
	if (Index != INDEX_NONE && ShotPool[Index])
	{
		ShotPool[Index]->SetWorldLocation(Where);
		// What it left behind fades by itself.
		ShotPool[Index]->Deactivate();
		ShotIds[Index] = 0;
	}
}

void UCenizaAbilityEffects::EndShots()
{
	for (int32 Index = 0; Index < ShotPool.Num(); ++Index)
	{
		if (ShotIds[Index] != 0 && ShotPool[Index])
		{
			ShotPool[Index]->DeactivateImmediate();
			ShotIds[Index] = 0;
		}
	}
}

void UCenizaAbilityEffects::StartTrail(USceneComponent& Root, bool bReduced)
{
	UNiagaraSystem* System = bReduced ? ReducedTrailSystem : TrailSystem;
	if (!System)
	{
		return;
	}
	if (!Trail || Trail->GetAsset() != System || Trail->GetAttachParent() != &Root)
	{
		if (Trail)
		{
			Trail->DestroyComponent();
		}
		Trail = UNiagaraFunctionLibrary::SpawnSystemAttached(
			System, &Root, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false, false);
	}
	if (Trail)
	{
		Trail->Activate(true);
	}
}

void UCenizaAbilityEffects::StopTrail()
{
	if (Trail)
	{
		Trail->Deactivate();
	}
}
