#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"

#include "CenizaAbilityEffects.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class UMaterialInstanceDynamic;

/**
 * What is seen of the abilities and of the things they change: the Niagara effects (/Game/VFX), the lit and unlit pieces of
 * torches, prisms and shrines, and the pieces of a broken crystal barrier. It decides nothing: who calls it has already asked
 * the rules and, for every burst of light, the flash limiter.
 */
UCLASS()
class CENIZAYLUZ_API UCenizaAbilityEffects : public UObject
{
	GENERATED_BODY()

public:
	/** Loads the effects and makes the pool of shots. A missing effect is only not seen (with a warning). */
	void Load(UWorld& World);

	/** Takes everything away (leaving the zone). */
	void Clear();

	/** A piece of the map tagged [Part, id, state] with state Lit, Unlit, Whole or Shard. */
	void AddPart(AActor& Actor);

	/** Shows the "Lit" pieces of a torch, a prism or a shrine, or its "Unlit" ones. */
	void SetLit(FName Id, bool bLit);

	/** True if the "Lit" pieces of this id are shown (for the tests and the log). */
	bool IsLit(FName Id) const;

	/** The whole crystal goes and its pieces come apart and fade. bStill: they only fade, without moving. */
	void BreakBarrier(FName Id, const FVector& Centre, bool bStill);

	/**
	 * One burst each. The caller has been authorized by the flash limiter. Cast comes out of the casting hand of Body and
	 * follows it (Where if it has none): only the look, the shot itself starts where the rules say.
	 */
	void Cast(USceneComponent& Body, const FVector& Where, const FRotator& Facing) const;
	void Impact(const FVector& Where) const;
	void Shatter(const FVector& Where, const FRotator& Facing) const;

	/** The light a shot carries: always shown. */
	void ShowShot(int32 ShotId, const FVector& Where);
	void EndShot(int32 ShotId, const FVector& Where);
	void EndShots();

	/** The trail that follows the Dash (bReduced: the one of "Reduce motion"). */
	void StartTrail(USceneComponent& Root, bool bReduced);
	void StopTrail();

	/** Per frame: the pieces of the barriers. */
	void Advance(double DeltaSeconds);

private:
	struct FParts
	{
		TArray<TWeakObjectPtr<AActor>> Lit;
		TArray<TWeakObjectPtr<AActor>> Unlit;
		TArray<TWeakObjectPtr<AActor>> Whole;
		TArray<TWeakObjectPtr<AActor>> Shards;
	};

	/** A piece of a broken barrier on its way out. */
	struct FShard
	{
		TWeakObjectPtr<AActor> Actor;
		TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Materials;
		FVector From = FVector::ZeroVector;
		FVector Away = FVector::ZeroVector;
		FRotator Turn = FRotator::ZeroRotator;
		FRotator Spin = FRotator::ZeroRotator;
		double Time = 0.0;
	};

	UNiagaraComponent* Burst(UNiagaraSystem* System, const FVector& Where, const FRotator& Facing) const;
	int32 FindShot(int32 ShotId) const;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> CastSystem;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> FlightSystem;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> ImpactSystem;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> TrailSystem;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> ReducedTrailSystem;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> BreakSystem;

	/** One per shot that can be alive, made on loading: nothing is created while playing with them. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UNiagaraComponent>> ShotPool;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Trail;

	TWeakObjectPtr<UWorld> OwnerWorld;
	/** Which shot each component of the pool shows; 0 if free. */
	TArray<int32> ShotIds;
	TMap<FName, FParts> Parts;
	TSet<FName> LitNow;
	TArray<FShard> Shards;
};
