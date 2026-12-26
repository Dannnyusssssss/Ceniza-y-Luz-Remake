#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "CenizaGroundTrace.h"
#include "CenizaGuardian.h"
#include "CenizaGuardianView.h"

#include "CenizaGuardianActor.generated.h"

class UCapsuleComponent;
class UCenizaGuardianAnimInstance;
class UDecalComponent;
class UMaterialInstanceDynamic;
class UNiagaraSystem;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/** What the Guardian is drawn with this frame. */
struct FCenizaGuardianFrame
{
	/** Share of the logic step already elapsed. */
	double Alpha = 1.0;
	/** 0 to 1: the soft tint of a blow that landed (already through the flash limiter). */
	double HitFlash = 0.0;
	bool bReduceMotion = false;
	/** The warnings show no change of light: "Reduce flashing", "Reduce motion" or the limiter said no. */
	bool bCalmMarks = false;
	/** Where the player's camera is (far away with none) and the seconds since the last frame. */
	FVector CameraAt = FVector(UE_BIG_NUMBER);
	double DeltaSeconds = 0.0;
};

/**
 * The body of the Guardian of Crystal and all that is seen of its attacks: the mesh with its armour in the same pose, the
 * spikes that come out of the ground and the warnings painted on it. It holds no rules and never ticks: Ceniza::FGuardian
 * decides and UCenizaBossSubsystem tells it what to draw. A missing asset is an error in the log and only that part is not
 * seen. The capsule shuts the way to the player and the camera, and lets shots and traces through.
 */
UCLASS()
class CENIZAYLUZ_API ACenizaGuardian : public AActor
{
	GENERATED_BODY()

public:
	ACenizaGuardian();

	/** Loads what it shows and sizes it. Returns how many assets are missing. */
	int32 Configure(const Ceniza::FGuardianParams& Params, const Ceniza::FGuardianViewParams& InView);

	/** Seconds of each clip, for the animator. */
	void ReadClipLengths(Ceniza::FGuardianClipLengths& Out) const;

	/** Places and draws it as the logic has it. */
	void Show(const Ceniza::FGuardian& Boss, const Ceniza::FGuardianPose& Pose, const FCenizaGuardianFrame& Frame);

	/** The armour coming apart, where it stands. bStill: the version with fewer, slower pieces and no flash. */
	void PlayArmorBreak(bool bStill);

	/** Height of the floor of the room, to look for the ground near it. */
	void SetFloor(double InFloorZ) { FloorZ = InFloorZ; }

	/** Height of the ground under At, near the floor of the room. */
	double FloorAt(const FVector2D& At);

	/** Where its core is (the lock and the shards look at it). */
	FVector GetCoreLocation() const;

	/** For the tests and the debug log. */
	bool IsArmorVisible() const;
	int32 GetVisibleMarkCount() const;

private:
	UStaticMeshComponent* MakeSpike();
	UDecalComponent* MakeMark(const TCHAR* Path, double Radius, TArray<TObjectPtr<UMaterialInstanceDynamic>>& Out, int32& Missing);
	void LoadBodyMaterials(USkeletalMeshComponent& Mesh);
	void ShowMarks(const Ceniza::FGuardian& Boss, const FVector& Ground, double Yaw, const FCenizaGuardianFrame& Frame);
	void ShowSpikes(const Ceniza::FGuardian& Boss, bool bGentle);
	void PlaceMark(UDecalComponent& Mark, UMaterialInstanceDynamic& Material, const Ceniza::FGuardianMark& State, const FVector& Where,
		double Yaw, bool bCalm);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCapsuleComponent> Capsule;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Body;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Armor;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaGuardianAnimInstance> AnimInstance;

	/** Every dynamic material of the body, the armour and their outline. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Spikes;

	UPROPERTY(Transient)
	TObjectPtr<UDecalComponent> SweepMark;

	UPROPERTY(Transient)
	TObjectPtr<UDecalComponent> ShardsMark;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UDecalComponent>> SpikeMarks;

	/** One per mark, in the order sweep, shards, spikes; null where the material is missing. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> MarkMaterials;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> BreakSystem;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> ReducedBreakSystem;

	Ceniza::FGuardianViewParams View;
	/** The body left out while the camera is inside it. */
	Ceniza::FGuardianBodyHide BodyHide;
	FCenizaGroundTrace GroundTrace;
	double FloorZ = 0.0;
	double HalfHeight = 0.0;
	float GlowValue = -1.0f;
	float DissolveValue = -1.0f;
	float FlashValue = -1.0f;
};
