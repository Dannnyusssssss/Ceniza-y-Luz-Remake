#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "CenizaBossSealActor.generated.h"

class UBoxComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * The barrier that shuts the way into the room of a boss while its fight is on. It holds no rules: Ceniza::FGuardianEncounter says
 * when it closes and opens. Closed, it stops the player, the enemies, what flies and the blows (a static body); it never stops
 * the camera, which the game does not move. It is seen as a lattice of crystal with wide holes between two tall shards, since the
 * camera is often behind it: it rises out of the floor to close and sinks back to open (at once with "Reduce motion"), and
 * nothing in it blinks or changes brightness.
 */
UCLASS()
class CENIZAYLUZ_API ACenizaBossSeal : public AActor
{
	GENERATED_BODY()

public:
	ACenizaBossSeal();

	/** Stands it over Area, with the floor at FloorZ. It starts open. */
	void Configure(const FBox2D& Area, double FloorZ);

	/** Shuts or opens the way. What is in the way changes at once; what is seen rises or sinks. */
	void SetClosed(bool bInClosed);

	bool IsClosed() const { return bClosed; }

	virtual void Tick(float DeltaSeconds) override;

private:
	/** Draws the barrier this far out of the floor (0 gone, 1 whole). */
	void ShowRise(double Value);
	bool IsReduceMotion() const;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UBoxComponent> Blocker;

	/** The flat lattice across the doorway. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Lattice;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LatticeMaterial;

	/** The two tall shards at its ends and the short ones along its foot. One component each: not made for instancing. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Shards;

	/** Where each shard stands when the barrier is whole, relative to the actor. */
	TArray<FTransform> ShardPlaces;

	double Rise = 0.0;
	bool bClosed = false;
};
