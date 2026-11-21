#include "CenizaInputSubsystem.h"

#include "CenizaBalance.h"
#include "CenizaSettingsSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaInputMap, Log, All);

using namespace Ceniza;

namespace
{
	/** Priority of the game's context among the player's mapping contexts. */
	constexpr int32 GameContextPriority = 0;

	UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(Outer, FName(Name), RF_Transient);
		Action->ValueType = Type;
		return Action;
	}

	UInputModifierSwizzleAxis* MakeSwizzle(UObject* Outer)
	{
		UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Outer);
		Swizzle->Order = EInputAxisSwizzle::YXZ;
		return Swizzle;
	}

	/** Dead zone used only if Input.StickDeadZone cannot be read from DT_Balance (an error is logged then): a safe, wide one. */
	constexpr float FallbackStickDeadZone = 0.25f;

	UInputModifierDeadZone* MakeDeadZone(UObject* Outer, float Size)
	{
		UInputModifierDeadZone* DeadZone = NewObject<UInputModifierDeadZone>(Outer);
		DeadZone->Type = EDeadZoneType::Radial;
		DeadZone->LowerThreshold = Size;
		DeadZone->UpperThreshold = 1.0f;
		return DeadZone;
	}
} // namespace

void UCenizaInputSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FCenizaInputTuning Tuning;
	StickDeadZone = CenizaBalance::LoadInputTuning(Tuning) ? Tuning.StickDeadZone : FallbackStickDeadZone;
	CreateActions();

	FInputBindings Bindings = MakeDefaultBindings();
	if (const ULocalPlayer* Player = GetLocalPlayer())
	{
		if (UCenizaSettingsSubsystem* Settings = Player->GetGameInstance()->GetSubsystem<UCenizaSettingsSubsystem>())
		{
			Bindings = Settings->GetSettings().Bindings;
			Settings->OnSettingsChanged.AddUObject(this, &UCenizaInputSubsystem::OnSettingsChanged);
		}
	}
	Rebuild(Bindings);
}

void UCenizaInputSubsystem::Deinitialize()
{
	if (const ULocalPlayer* Player = GetLocalPlayer())
	{
		if (UCenizaSettingsSubsystem* Settings = Player->GetGameInstance()->GetSubsystem<UCenizaSettingsSubsystem>())
		{
			Settings->OnSettingsChanged.RemoveAll(this);
		}
	}
	RemoveContext();
	Super::Deinitialize();
}

void UCenizaInputSubsystem::CreateActions()
{
	Context = NewObject<UInputMappingContext>(this, TEXT("CenizaGameContext"), RF_Transient);
	MoveAction = MakeAction(this, TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookMouseAction = MakeAction(this, TEXT("IA_LookMouse"), EInputActionValueType::Axis2D);
	LookStickAction = MakeAction(this, TEXT("IA_LookStick"), EInputActionValueType::Axis2D);

	ButtonActions.Reset();
	ButtonActions.SetNum(GameActionCount);
	for (int32 Index = 0; Index < GameActionCount; ++Index)
	{
		const EGameAction Action = static_cast<EGameAction>(Index);
		const bool bFeedsAxis = Action <= EGameAction::MoveRight || Action >= EGameAction::CameraLeft;
		if (!bFeedsAxis)
		{
			const FString Name = FString(TEXT("IA_")) + GetActionId(Action);
			ButtonActions[Index] = MakeAction(this, *Name, EInputActionValueType::Boolean);
		}
	}
	// The player must be able to resume with the pause key while the game is paused.
	ButtonActions[static_cast<int32>(EGameAction::Pause)]->bTriggerWhenPaused = true;
}

UInputAction* UCenizaInputSubsystem::GetButtonAction(EGameAction Action) const
{
	const int32 Index = static_cast<int32>(Action);
	return ButtonActions.IsValidIndex(Index) ? ButtonActions[Index].Get() : nullptr;
}

void UCenizaInputSubsystem::MapBinding(EGameAction Action, const FKey& Key)
{
	switch (Action)
	{
		case EGameAction::MoveForward:
		case EGameAction::MoveBack:
		case EGameAction::MoveLeft:
		case EGameAction::MoveRight:
		case EGameAction::CameraLeft:
		case EGameAction::CameraRight:
		case EGameAction::CameraUp:
		case EGameAction::CameraDown:
		{
			// A key gives (1, 0): swizzle moves it to the Y axis (forward, up) and negate flips it (back, left, down, left).
			const bool bIsMove = Action <= EGameAction::MoveRight;
			UInputAction* Axis = bIsMove ? MoveAction.Get() : LookStickAction.Get();
			const bool bOnY = Action == EGameAction::MoveForward || Action == EGameAction::MoveBack || Action == EGameAction::CameraUp ||
							  Action == EGameAction::CameraDown;
			const bool bNegative = Action == EGameAction::MoveBack || Action == EGameAction::MoveLeft ||
								   Action == EGameAction::CameraLeft || Action == EGameAction::CameraDown;
			FEnhancedActionKeyMapping& Mapping = Context->MapKey(Axis, Key);
			if (bOnY)
			{
				Mapping.Modifiers.Add(MakeSwizzle(Context));
			}
			if (bNegative)
			{
				Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(Context));
			}
			break;
		}
		default:
			if (UInputAction* Button = GetButtonAction(Action))
			{
				Context->MapKey(Button, Key);
			}
			break;
	}
}

void UCenizaInputSubsystem::Rebuild(const FInputBindings& Bindings)
{
	Context->UnmapAll();

	for (int32 ActionIndex = 0; ActionIndex < GameActionCount; ++ActionIndex)
	{
		const EGameAction Action = static_cast<EGameAction>(ActionIndex);
		for (int32 Slot = 0; Slot < BindingSlotCount; ++Slot)
		{
			const FString& Name = Bindings.Get(Action).Slots[Slot];
			if (Name.IsEmpty())
			{
				continue;
			}
			const FKey Key{FName(*Name)};
			if (Key.IsValid())
			{
				MapBinding(Action, Key);
			}
		}
	}

	// Fixed analog bindings: they are not rebindable.
	Context->MapKey(MoveAction, EKeys::Gamepad_Left2D).Modifiers.Add(MakeDeadZone(Context, StickDeadZone));
	Context->MapKey(LookMouseAction, EKeys::Mouse2D);
	Context->MapKey(LookStickAction, EKeys::Gamepad_Right2D).Modifiers.Add(MakeDeadZone(Context, StickDeadZone));

	if (bInstalled)
	{
		if (const ULocalPlayer* Player = GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Input = Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				Input->RequestRebuildControlMappings();
			}
		}
	}
}

void UCenizaInputSubsystem::InstallContext()
{
	if (const ULocalPlayer* Player = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Input = Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			Input->AddMappingContext(Context, GameContextPriority);
			bInstalled = true;
			UE_LOG(LogCenizaInputMap, Log, TEXT("Input context installed with %d mappings."), Context->GetMappings().Num());
		}
	}
}

void UCenizaInputSubsystem::RemoveContext()
{
	if (!bInstalled)
	{
		return;
	}
	if (const ULocalPlayer* Player = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Input = Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			Input->RemoveMappingContext(Context);
		}
	}
	bInstalled = false;
}

void UCenizaInputSubsystem::OnSettingsChanged(const FSettings& Settings)
{
	Rebuild(Settings.Bindings);
}
