#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** Every action the player can bind to a key or button. Add new ones at the end (saved settings name them by id). */
	enum class EGameAction : uint8
	{
		MoveForward,
		MoveBack,
		MoveLeft,
		MoveRight,
		/** Hold to walk instead of run. */
		Walk,
		Attack,
		Dodge,
		/** Pulse of Light ability. */
		Pulse,
		/** Dash ability. */
		Dash,
		Interact,
		Inventory,
		Pause,
		Mute,
		/** Lock the target (never turns the camera). */
		LockOn,
		/** Camera turn with keys; the mouse and the right stick turn it too and are not rebindable. */
		CameraLeft,
		CameraRight,
		CameraUp,
		CameraDown,
		Count
	};

	inline constexpr int32 GameActionCount = static_cast<int32>(EGameAction::Count);

	/** Slots per action: the first KeyboardSlotCount are keyboard or mouse keys, the rest are gamepad buttons. */
	inline constexpr int32 KeyboardSlotCount = 2;
	inline constexpr int32 GamepadSlotCount = 2;
	inline constexpr int32 BindingSlotCount = KeyboardSlotCount + GamepadSlotCount;

	/** Longest key name accepted. */
	inline constexpr int32 MaxKeyNameLength = 32;

	/** One action's keys. An empty slot means "nothing bound". Key names are the engine's (`LeftShift`, `Gamepad_FaceButton_Bottom`). */
	struct FActionBinding
	{
		FString Slots[BindingSlotCount];

		bool operator==(const FActionBinding& Other) const = default;
	};

	/** All bindings of the player. A default-constructed value is empty; MakeDefaultBindings gives the standard ones. */
	struct FInputBindings
	{
		FActionBinding Actions[GameActionCount];

		const FActionBinding& Get(EGameAction Action) const { return Actions[static_cast<int32>(Action)]; }

		FActionBinding& GetMutable(EGameAction Action) { return Actions[static_cast<int32>(Action)]; }

		bool operator==(const FInputBindings& Other) const = default;
	};

	enum class EBindResult : uint8
	{
		Ok,
		/** The action or the slot does not exist. */
		InvalidSlot,
		/** The action does not use that slot (movement and camera have no gamepad buttons: they use the sticks). */
		UnavailableSlot,
		/** Not a key name the game knows (also covers keys that are never game keys, such as Ctrl and Tab). */
		UnknownKey,
		/** A gamepad button in a keyboard slot or the other way round. */
		WrongDevice,
		/** Escape is reserved for Pause: menus use it to go back. */
		ReservedKey,
		/** Another action already uses that key. See FBindingConflict. */
		Conflict,
		/** The same action already has that key in another slot. */
		AlreadyBound,
		/** The change would leave a required action with nothing bound on that device. */
		WouldLeaveRequiredEmpty,
	};

	/** What to do when the key is taken by another action. */
	enum class EConflictPolicy : uint8
	{
		/** Do nothing and report the conflict. */
		Reject,
		/** The other action receives the key this slot had. Fails if that would leave a required action empty. */
		Swap,
	};

	struct FBindingConflict
	{
		EGameAction Action = EGameAction::Count;
		int32 Slot = INDEX_NONE;
	};

	/** The standard bindings (the web version's keys adapted to desktop, plus the gamepad). */
	CENIZALOGIC_API FInputBindings MakeDefaultBindings();

	/** Stable text id of an action (`move_forward`, `dodge`...). Used in the settings file. */
	CENIZALOGIC_API const TCHAR* GetActionId(EGameAction Action);

	CENIZALOGIC_API bool TryGetActionFromId(const FString& Id, EGameAction& OutAction);

	/** All key names the game accepts, in canonical case. Every one is a real engine key (a game test checks it). */
	CENIZALOGIC_API TConstArrayView<const TCHAR*> GetKnownKeyNames();

	CENIZALOGIC_API bool IsKnownKey(const FString& KeyName);

	CENIZALOGIC_API bool IsGamepadKey(const FString& KeyName);

	/** False for the slots an action does not use (the sticks cover movement and camera on a gamepad). */
	CENIZALOGIC_API bool IsSlotAvailable(EGameAction Action, int32 Slot);

	/**
	 * While a slot waits for its new key: true if this one gives up instead. Escape always does; the gamepad's B and Menu
	 * buttons do on a keyboard slot, so the screen can be left with the pad alone.
	 */
	inline bool IsCaptureCancel(int32 Slot, const FString& KeyName)
	{
		if (KeyName == TEXT("Escape"))
		{
			return true;
		}
		return Slot < KeyboardSlotCount && (KeyName == TEXT("Gamepad_FaceButton_Right") || KeyName == TEXT("Gamepad_Special_Right"));
	}

	/** A required action must always keep at least one binding on each device it uses (so the game can always be played and paused). */
	CENIZALOGIC_API bool IsRequiredAction(EGameAction Action);

	/**
	 * Checks whether Key can go into the slot, without changing anything. An empty key means "unbind" and is valid
	 * unless it would leave a required action empty. If the result is Conflict, OutConflict says who has the key.
	 */
	CENIZALOGIC_API EBindResult CheckBinding(
		const FInputBindings& Bindings, EGameAction Action, int32 Slot, const FString& Key, FBindingConflict* OutConflict = nullptr);

	/** Binds Key to the slot (checks first; changes nothing unless it returns Ok). */
	CENIZALOGIC_API EBindResult SetBinding(FInputBindings& Bindings, EGameAction Action, int32 Slot, const FString& Key,
		EConflictPolicy Policy = EConflictPolicy::Reject, FBindingConflict* OutConflict = nullptr);

	/** Back to the standard bindings, all of them or one action. */
	CENIZALOGIC_API void RestoreDefaults(FInputBindings& Bindings);

	CENIZALOGIC_API void RestoreDefaultAction(FInputBindings& Bindings, EGameAction Action);

	/** True if the whole set is consistent: known keys on the right device, no key twice, required actions bound. */
	CENIZALOGIC_API bool AreBindingsValid(const FInputBindings& Bindings);

	/** True if one action's keys are valid on their own (known, right device, no repeats, required kept). */
	CENIZALOGIC_API bool IsActionBindingValid(EGameAction Action, const FActionBinding& Binding);

	/** Returns a valid set: any action with bad keys goes back to its default, and if keys are still shared, everything does. */
	CENIZALOGIC_API FInputBindings SanitizeBindings(const FInputBindings& Bindings);

	/** One action's keys as `slot0;slot1;slot2;slot3` (at most BindingSlotCount * MaxKeyNameLength + 3 characters). */
	CENIZALOGIC_API FString SerializeActionBinding(const FActionBinding& Binding);

	/** Reads that text. False (and Out unchanged) if the format or a key is wrong. Does not check conflicts with other actions. */
	CENIZALOGIC_API bool TryParseActionBinding(EGameAction Action, const FString& Text, FActionBinding& Out);
} // namespace Ceniza
