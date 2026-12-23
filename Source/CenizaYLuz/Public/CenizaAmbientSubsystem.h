#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"

#include "CenizaSettings.h"

#include "CenizaAmbientSubsystem.generated.h"

class UMaterialParameterCollection;

/**
 * Tells the materials of the scenery what the player asked for: "Reduce flashing" and "Reduce motion" are written into
 * MPC_Ambient (ReduceFlicker, ReduceMotion) when a level begins and whenever the settings change, so lamps stop
 * flickering and the fireflies stay still.
 */
UCLASS()
class CENIZAYLUZ_API UCenizaAmbientSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** The collection and the names of its two parameters. */
	static const TCHAR* GetCollectionPath();
	static const FName ReduceFlickerName;
	static const FName ReduceMotionName;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void Write(const Ceniza::FSettings& Settings);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> Collection;

	FDelegateHandle SettingsHandle;
};
