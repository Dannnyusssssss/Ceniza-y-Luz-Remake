#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "CenizaEnemyProjectile.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 * The body of one projectile of a Shooter. The flight (straight line, speed, life, reaching the player) is Ceniza::FProjectileField,
 * which the arena director advances; this actor only shows the ember where the logic says and is reused (the director keeps as many as the
 * field can hold). No collision and no tick: the walls are checked by the director with a sweep.
 */
UCLASS()
class CENIZAYLUZ_API ACenizaEnemyProjectile : public AActor
{
	GENERATED_BODY()

public:
	ACenizaEnemyProjectile();

	/** The mesh it shows. */
	void SetShape(UStaticMesh* Shape);

	/** Starts showing the projectile with this id of the field at Location. */
	void Launch(int32 InProjectileId, const FVector& Location, const FVector2D& Direction);

	/** Moves it (the height stays). */
	void MoveTo(const FVector2D& Position);

	/** Hides it and frees it for another shot. */
	void Release();

	bool IsInUse() const { return ProjectileId != INDEX_NONE; }

	int32 GetProjectileId() const { return ProjectileId; }

	/** Where it was drawn last: the start of the sweep of the next step. */
	const FVector& GetLastLocation() const { return LastLocation; }

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

	FVector LastLocation = FVector::ZeroVector;
	int32 ProjectileId = INDEX_NONE;
};
