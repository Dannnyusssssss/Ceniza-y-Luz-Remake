#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "CenizaCombo.h"
#include "CenizaHit.h"
#include "CenizaLogicEvent.h"
#include "CenizaPlayerStrike.h"

#include "CenizaDummy.generated.h"

class UCapsuleComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * The practice dummy: it takes the Blade of Light's blows (the rules are Ceniza::FDummy and Ceniza::IsInStrikeZone), shows a
 * soft tint (the material parameter HitFlash) that always goes through the flash limiter, goes down at zero health and
 * stands up again after a while. No blood: only the tint, and it disappears while it is down. It ticks only while it
 * has something to animate.
 */
UCLASS()
class CENIZAYLUZ_API ACenizaDummy : public AActor
{
	GENERATED_BODY()

public:
	ACenizaDummy();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Offers it a swing: if the dummy is in the strike zone, not covered (IsBlocked) and not hit by this swing yet, it takes the
	 * damage.
	 * Appends the logic events (HitLanded, EntityDefeated) to Events. True if it was hit.
	 */
	bool TryReceiveSwing(const FVector2D& AttackerPos, double FacingYaw, const Ceniza::FComboStepParams& Swing, int32 SwingId, int64 Step,
		TArray<Ceniza::FLogicEvent>& Events, Ceniza::FIsStrikeBlocked IsBlocked);

	const Ceniza::FDummy& GetLogic() const { return Logic; }

	const Ceniza::FDummyParams& GetParams() const { return Params; }

	/** Current strength of the hit tint, 0 to 1 (for tests and the debug overlay). */
	float GetFlashIntensity() const { return FlashIntensity; }

	/** Id the logic events carry as their target. */
	static constexpr int32 LogicTargetId = 1;

private:
	void ShowStanding(bool bStanding);
	void StartFlash();
	void SetFlashIntensity(float Intensity);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCapsuleComponent> Body;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** One dynamic material per slot of the mesh, to drive HitFlash. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	Ceniza::FDummy Logic;
	Ceniza::FDummyParams Params;
	double FlashDuration = 0.0;
	double FlashLeft = 0.0;
	float FlashIntensity = 0.0f;
	bool bReady = false;
	bool bFlashing = false;
};
