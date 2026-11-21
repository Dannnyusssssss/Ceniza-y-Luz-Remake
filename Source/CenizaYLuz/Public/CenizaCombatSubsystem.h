#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"

#include "CenizaCombo.h"
#include "CenizaLogicEvent.h"

#include "CenizaCombatSubsystem.generated.h"

class ACenizaDummy;

/**
 * Knows the targets of the world: each one registers when it starts and leaves when it ends, so a blow never searches
 * for actors. Resolving a swing offers it to every target (there are only a few); each one decides with the pure rules.
 */
UCLASS()
class CENIZAYLUZ_API UCenizaCombatSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void RegisterDummy(ACenizaDummy* Dummy);
	void UnregisterDummy(ACenizaDummy* Dummy);

	/**
	 * Offers the swing to every target. Returns how many were hit; their events are appended to Events.
	 * AttackerPos is on the ground plane (cm) and FacingYaw in radians.
	 */
	int32 ResolveSwing(const FVector2D& AttackerPos, double FacingYaw, const Ceniza::FComboStepParams& Swing, int32 SwingId, int64 Step,
		TArray<Ceniza::FLogicEvent>& Events);

	/** The first registered dummy (the debug overlay shows its health), or null. */
	ACenizaDummy* GetFirstDummy() const;

	int32 GetDummyCount() const { return Dummies.Num(); }

private:
	TArray<TWeakObjectPtr<ACenizaDummy>> Dummies;
};
