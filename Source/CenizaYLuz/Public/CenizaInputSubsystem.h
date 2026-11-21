#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"

#include "CenizaInputBindings.h"
#include "CenizaSettings.h"

#include "CenizaInputSubsystem.generated.h"

class UInputAction;
class UInputMappingContext;

/**
 * Builds the Enhanced Input actions and the mapping context in code (no assets) from the player's bindings, and
 * rebuilds the context when the settings change (the rebinding screen only has to change the settings).
 *
 * Actions: Move (Axis2D: keys, left stick), LookMouse (Axis2D: mouse movement, a turn per frame), LookStick (Axis2D:
 * right stick and camera keys, a turn rate) and one button per other action (Walk, Attack, Dodge, ...).
 */
UCLASS()
class CENIZAYLUZ_API UCenizaInputSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Adds the context to the player's input. Safe to call more than once. */
	void InstallContext();

	void RemoveContext();

	UInputAction* GetMoveAction() const { return MoveAction; }

	UInputAction* GetLookMouseAction() const { return LookMouseAction; }

	UInputAction* GetLookStickAction() const { return LookStickAction; }

	/** The button action of a bindable action (null for movement and camera keys, which feed the axis actions). */
	UInputAction* GetButtonAction(Ceniza::EGameAction Action) const;

	/** Maps the context again from these bindings. */
	void Rebuild(const Ceniza::FInputBindings& Bindings);

private:
	void CreateActions();
	void MapBinding(Ceniza::EGameAction Action, const FKey& Key);
	void OnSettingsChanged(const Ceniza::FSettings& Settings);

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> Context;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LookMouseAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LookStickAction;

	/** One per EGameAction; null where the action feeds an axis action. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> ButtonActions;

	float StickDeadZone = 0.0f;
	bool bInstalled = false;
};
