#include "CenizaPlayerCharacter.h"

#include "CenizaInputSubsystem.h"
#include "CenizaInputTuning.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaInput, Log, All);

using namespace Ceniza;

void ACenizaPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	const APlayerController* Pilot = Cast<APlayerController>(GetController());
	const ULocalPlayer* Local = Pilot ? Pilot->GetLocalPlayer() : nullptr;
	UCenizaInputSubsystem* Actions = Local ? Local->GetSubsystem<UCenizaInputSubsystem>() : nullptr;
	if (!Input || !Actions)
	{
		UE_LOG(LogCenizaInput, Error, TEXT("Enhanced Input or the Ceniza input subsystem is missing: the character cannot be controlled."));
		return;
	}

	// Movement and camera feed the character as state; the dodge is an event, held until the next logic step.
	Input->BindAction(Actions->GetMoveAction(), ETriggerEvent::Triggered, this, &ACenizaPlayerCharacter::OnMove);
	Input->BindAction(Actions->GetMoveAction(), ETriggerEvent::Completed, this, &ACenizaPlayerCharacter::OnMoveReleased);
	Input->BindAction(Actions->GetMoveAction(), ETriggerEvent::Canceled, this, &ACenizaPlayerCharacter::OnMoveReleased);
	Input->BindAction(Actions->GetLookMouseAction(), ETriggerEvent::Triggered, this, &ACenizaPlayerCharacter::OnLookMouse);
	Input->BindAction(Actions->GetLookStickAction(), ETriggerEvent::Triggered, this, &ACenizaPlayerCharacter::OnLookStick);
	Input->BindAction(Actions->GetLookStickAction(), ETriggerEvent::Completed, this, &ACenizaPlayerCharacter::OnLookStickReleased);
	Input->BindAction(Actions->GetLookStickAction(), ETriggerEvent::Canceled, this, &ACenizaPlayerCharacter::OnLookStickReleased);
	if (const UInputAction* Walk = Actions->GetButtonAction(EGameAction::Walk))
	{
		Input->BindAction(Walk, ETriggerEvent::Started, this, &ACenizaPlayerCharacter::OnWalkPressed);
		Input->BindAction(Walk, ETriggerEvent::Completed, this, &ACenizaPlayerCharacter::OnWalkReleased);
		Input->BindAction(Walk, ETriggerEvent::Canceled, this, &ACenizaPlayerCharacter::OnWalkReleased);
	}
	if (const UInputAction* Dodge = Actions->GetButtonAction(EGameAction::Dodge))
	{
		Input->BindAction(Dodge, ETriggerEvent::Started, this, &ACenizaPlayerCharacter::OnDodgePressed);
	}
	if (const UInputAction* Attack = Actions->GetButtonAction(EGameAction::Attack))
	{
		// Held, the combo repeats (accessibility: no need to tap).
		Input->BindAction(Attack, ETriggerEvent::Started, this, &ACenizaPlayerCharacter::OnAttackPressed);
		Input->BindAction(Attack, ETriggerEvent::Completed, this, &ACenizaPlayerCharacter::OnAttackReleased);
		Input->BindAction(Attack, ETriggerEvent::Canceled, this, &ACenizaPlayerCharacter::OnAttackReleased);
	}
	if (const UInputAction* Pulse = Actions->GetButtonAction(EGameAction::Pulse))
	{
		Input->BindAction(Pulse, ETriggerEvent::Started, this, &ACenizaPlayerCharacter::OnPulsePressed);
	}
	if (const UInputAction* Dash = Actions->GetButtonAction(EGameAction::Dash))
	{
		Input->BindAction(Dash, ETriggerEvent::Started, this, &ACenizaPlayerCharacter::OnDashPressed);
	}
	if (const UInputAction* LockOn = Actions->GetButtonAction(EGameAction::LockOn))
	{
		Input->BindAction(LockOn, ETriggerEvent::Started, this, &ACenizaPlayerCharacter::OnLockPressed);
	}
}

void ACenizaPlayerCharacter::OnMove(const FInputActionValue& Value)
{
	MoveInput = Value.Get<FVector2D>();
}

void ACenizaPlayerCharacter::OnMoveReleased()
{
	MoveInput = FVector2D::ZeroVector;
}

void ACenizaPlayerCharacter::OnLookMouse(const FInputActionValue& Value)
{
	// Mouse movement is already a distance for this frame: it does not depend on the frame time.
	const FVector2D Delta = Value.Get<FVector2D>();
	const double RadiansPerUnit = Tuning.Input.MouseRadiansPerCount / CenizaInputTuning::EngineMouseScale;
	ApplyLook(Delta.X * RadiansPerUnit, Delta.Y * RadiansPerUnit);
}

void ACenizaPlayerCharacter::OnLookStick(const FInputActionValue& Value)
{
	// A stick or key gives a turn speed: scale it by the frame time.
	const FVector2D Push = Value.Get<FVector2D>();
	const double Step = Tuning.Input.LookRadiansPerSecond * GetWorld()->GetDeltaSeconds();
	ApplyLook(Push.X * Step, Push.Y * Step);
	// With a target held, a firm push to a side also moves the lock to the next enemy there (the camera is the player's alone).
	TrySwitchLock(Push.X);
}

void ACenizaPlayerCharacter::OnWalkPressed()
{
	bWalkHeld = true;
}

void ACenizaPlayerCharacter::OnWalkReleased()
{
	bWalkHeld = false;
}

void ACenizaPlayerCharacter::OnDodgePressed()
{
	bDodgeQueued = true;
}

void ACenizaPlayerCharacter::OnAttackPressed()
{
	bAttackQueued = true;
	bAttackHeld = true;
}

void ACenizaPlayerCharacter::OnAttackReleased()
{
	bAttackHeld = false;
}

void ACenizaPlayerCharacter::OnPulsePressed()
{
	bPulseQueued = true;
}

void ACenizaPlayerCharacter::OnDashPressed()
{
	bDashQueued = true;
}
