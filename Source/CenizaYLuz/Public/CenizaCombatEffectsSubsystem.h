#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"

#include "CenizaGroundTrace.h"
#include "CenizaLogicEvent.h"

#include "CenizaCombatEffectsSubsystem.generated.h"

class ACenizaEnemy;
class ACenizaPlayerCharacter;
class UCenizaArenaSubsystem;
class UCenizaFeedbackSubsystem;
class UDecalComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/** One flat mark on the floor and its material. */
USTRUCT()
struct FCenizaFloorMark
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UDecalComponent> Decal;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;
};

/** The front of one stone wave: its arrow on the floor and the rocks that break out of it. */
USTRUCT()
struct FCenizaWaveFront
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	FCenizaFloorMark Mark;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Rocks;

	/** The wave it shows, or INDEX_NONE when free. */
	int32 WaveId = INDEX_NONE;
	FVector2D Direction = FVector2D(1.0, 0.0);
	double HalfWidth = 0.0;
	double Ground = 0.0;
	/** Above 0 while the rocks of a wave a wall stopped are still sinking. */
	double Settle = 0.0;
};

/**
 * What is seen of the fighting tools and of the tricks of the enemies. It only reads the game and holds no rules: the warning
 * of the stone wave on the floor (the one thing that tells it apart from the Brute's blow) and the wave itself, the shield
 * where an enemy turns a shot aside, the ring around a player protected by a potion and the rim of the Blade while a
 * counter-attack waits. Nothing blinks: the only flash (a perfect dodge) goes through the flash limiter, and "Reduce motion"
 * leaves out what only moves.
 */
UCLASS()
class CENIZAYLUZ_API UCenizaCombatEffectsSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	bool LoadAssets();
	void BindPlayer(ACenizaPlayerCharacter& Character);
	FCenizaFloorMark MakeMark(UMaterialInterface* Base);
	UStaticMeshComponent* MakeMesh(UStaticMesh* Mesh, UMaterialInterface* Material);

	void UpdateLanes(const UCenizaArenaSubsystem& Arena);
	void UpdateWaves(const UCenizaArenaSubsystem& Arena, float DeltaTime);
	void UpdateGuardRing(const ACenizaPlayerCharacter& Character);
	void UpdateBladeHalo(const ACenizaPlayerCharacter& Character, float DeltaTime);
	void UpdateShields(float DeltaTime);

	void OnArenaEvent(const Ceniza::FLogicEvent& Event);
	void OnPulseResisted(int32 EnemyId, const FVector& EnemyLocation);
	void OnPerfectDodge();

	/** Holds the components: nothing else in the world. */
	UPROPERTY(Transient)
	TObjectPtr<AActor> Holder;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaFeedbackSubsystem> Feedback;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> LaneMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> FrontMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> RingMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SignMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> HaloMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> Quad;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> RockMesh;

	UPROPERTY(Transient)
	TArray<FCenizaFloorMark> Lanes;

	UPROPERTY(Transient)
	TArray<FCenizaWaveFront> Fronts;

	UPROPERTY(Transient)
	FCenizaFloorMark GuardRing;

	/** The shields of turned shots: the mesh, its material and how long each has left. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Shields;

	TArray<double> ShieldLeft;

	/** A copy of the Blade, a child of it, drawn as its rim. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BladeHalo;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BladeHaloMaterial;

	TWeakObjectPtr<ACenizaPlayerCharacter> Player;
	FCenizaGroundTrace WallTrace;
	/** Seconds left of the single flash of a perfect dodge. */
	double FlashLeft = 0.0;
	bool bAssetsTried = false;
	bool bAssetsLoaded = false;
};
