#include "CenizaInputBindings.h"

namespace Ceniza
{
	namespace
	{
		constexpr const TCHAR* ActionIds[GameActionCount] = {
			TEXT("move_forward"),
			TEXT("move_back"),
			TEXT("move_left"),
			TEXT("move_right"),
			TEXT("walk"),
			TEXT("attack"),
			TEXT("dodge"),
			TEXT("pulse"),
			TEXT("dash"),
			TEXT("interact"),
			TEXT("inventory"),
			TEXT("pause"),
			TEXT("mute"),
			TEXT("lock_on"),
			TEXT("camera_left"),
			TEXT("camera_right"),
			TEXT("camera_up"),
			TEXT("camera_down"),
		};

		constexpr TCHAR SlotSeparator = TEXT(';');
		constexpr const TCHAR* EscapeKey = TEXT("Escape");

		bool IsGamepadSlot(int32 Slot)
		{
			return Slot >= KeyboardSlotCount;
		}

		bool IsValidAction(EGameAction Action)
		{
			return static_cast<int32>(Action) >= 0 && Action < EGameAction::Count;
		}

		/** Standard keys of one action: two keyboard or mouse keys, then two gamepad buttons (empty = nothing). */
		struct FDefaultRow
		{
			const TCHAR* Slots[BindingSlotCount];
		};

		FDefaultRow DefaultRowFor(EGameAction Action)
		{
			switch (Action)
			{
				case EGameAction::MoveForward:
					return {TEXT("W"), TEXT(""), TEXT(""), TEXT("")};
				case EGameAction::MoveBack:
					return {TEXT("S"), TEXT(""), TEXT(""), TEXT("")};
				case EGameAction::MoveLeft:
					return {TEXT("A"), TEXT(""), TEXT(""), TEXT("")};
				case EGameAction::MoveRight:
					return {TEXT("D"), TEXT(""), TEXT(""), TEXT("")};
				case EGameAction::Walk:
					return {TEXT("LeftShift"), TEXT("RightShift"), TEXT("Gamepad_LeftShoulder"), TEXT("")};
				case EGameAction::Attack:
					return {TEXT("LeftMouseButton"), TEXT("J"), TEXT("Gamepad_FaceButton_Left"), TEXT("")};
				case EGameAction::Dodge:
					return {TEXT("SpaceBar"), TEXT(""), TEXT("Gamepad_FaceButton_Bottom"), TEXT("")};
				case EGameAction::Pulse:
					return {TEXT("Q"), TEXT(""), TEXT("Gamepad_RightShoulder"), TEXT("")};
				case EGameAction::Dash:
					return {TEXT("R"), TEXT(""), TEXT("Gamepad_RightTrigger"), TEXT("")};
				case EGameAction::Interact:
					return {TEXT("E"), TEXT(""), TEXT("Gamepad_FaceButton_Top"), TEXT("")};
				case EGameAction::Inventory:
					return {TEXT("I"), TEXT(""), TEXT("Gamepad_Special_Left"), TEXT("")};
				case EGameAction::Pause:
					return {TEXT("Escape"), TEXT("P"), TEXT("Gamepad_Special_Right"), TEXT("")};
				case EGameAction::Mute:
					return {TEXT("M"), TEXT(""), TEXT(""), TEXT("")};
				case EGameAction::LockOn:
					return {TEXT("MiddleMouseButton"), TEXT("T"), TEXT("Gamepad_LeftTrigger"), TEXT("")};
				case EGameAction::CameraLeft:
					return {TEXT("Left"), TEXT(""), TEXT(""), TEXT("")};
				case EGameAction::CameraRight:
					return {TEXT("Right"), TEXT(""), TEXT(""), TEXT("")};
				case EGameAction::CameraUp:
					return {TEXT("Up"), TEXT(""), TEXT(""), TEXT("")};
				case EGameAction::CameraDown:
					return {TEXT("Down"), TEXT(""), TEXT(""), TEXT("")};
				default:
					return {TEXT(""), TEXT(""), TEXT(""), TEXT("")};
			}
		}

		FActionBinding DefaultBindingFor(EGameAction Action)
		{
			const FDefaultRow Row = DefaultRowFor(Action);
			FActionBinding Binding;
			for (int32 Slot = 0; Slot < BindingSlotCount; ++Slot)
			{
				Binding.Slots[Slot] = Row.Slots[Slot];
			}
			return Binding;
		}

		int32 CountBound(const FActionBinding& Binding, int32 FirstSlot, int32 EndSlot)
		{
			int32 Count = 0;
			for (int32 Slot = FirstSlot; Slot < EndSlot; ++Slot)
			{
				Count += Binding.Slots[Slot].IsEmpty() ? 0 : 1;
			}
			return Count;
		}

		/** Checks one action's keys on their own. Ok or the first problem found. */
		EBindResult ValidateAction(EGameAction Action, const FActionBinding& Binding)
		{
			for (int32 Slot = 0; Slot < BindingSlotCount; ++Slot)
			{
				const FString& Key = Binding.Slots[Slot];
				if (Key.IsEmpty())
				{
					continue;
				}
				if (!IsSlotAvailable(Action, Slot))
				{
					return EBindResult::UnavailableSlot;
				}
				if (!IsKnownKey(Key))
				{
					return EBindResult::UnknownKey;
				}
				if (IsGamepadKey(Key) != IsGamepadSlot(Slot))
				{
					return EBindResult::WrongDevice;
				}
				if (Key == EscapeKey && Action != EGameAction::Pause)
				{
					return EBindResult::ReservedKey;
				}
				for (int32 Before = 0; Before < Slot; ++Before)
				{
					if (Binding.Slots[Before] == Key)
					{
						return EBindResult::AlreadyBound;
					}
				}
			}
			if (IsRequiredAction(Action))
			{
				const bool bKeyboardEmpty = CountBound(Binding, 0, KeyboardSlotCount) == 0;
				const bool bGamepadEmpty =
					IsSlotAvailable(Action, KeyboardSlotCount) && CountBound(Binding, KeyboardSlotCount, BindingSlotCount) == 0;
				if (bKeyboardEmpty || bGamepadEmpty)
				{
					return EBindResult::WouldLeaveRequiredEmpty;
				}
			}
			return EBindResult::Ok;
		}

		/** Finds who holds Key, ignoring one slot (the one being changed). */
		bool FindHolder(
			const FInputBindings& Bindings, const FString& Key, EGameAction IgnoreAction, int32 IgnoreSlot, FBindingConflict& Out)
		{
			for (int32 ActionIndex = 0; ActionIndex < GameActionCount; ++ActionIndex)
			{
				for (int32 Slot = 0; Slot < BindingSlotCount; ++Slot)
				{
					const bool bIgnored = ActionIndex == static_cast<int32>(IgnoreAction) && Slot == IgnoreSlot;
					if (!bIgnored && Bindings.Actions[ActionIndex].Slots[Slot] == Key)
					{
						Out.Action = static_cast<EGameAction>(ActionIndex);
						Out.Slot = Slot;
						return true;
					}
				}
			}
			return false;
		}

		bool HaveSharedKeys(const FInputBindings& Bindings)
		{
			for (int32 ActionIndex = 0; ActionIndex < GameActionCount; ++ActionIndex)
			{
				for (int32 Slot = 0; Slot < BindingSlotCount; ++Slot)
				{
					const FString& Key = Bindings.Actions[ActionIndex].Slots[Slot];
					FBindingConflict Other;
					if (!Key.IsEmpty() && FindHolder(Bindings, Key, static_cast<EGameAction>(ActionIndex), Slot, Other))
					{
						return true;
					}
				}
			}
			return false;
		}
	} // namespace

	FInputBindings MakeDefaultBindings()
	{
		FInputBindings Bindings;
		RestoreDefaults(Bindings);
		return Bindings;
	}

	const TCHAR* GetActionId(EGameAction Action)
	{
		return IsValidAction(Action) ? ActionIds[static_cast<int32>(Action)] : TEXT("");
	}

	bool TryGetActionFromId(const FString& Id, EGameAction& OutAction)
	{
		for (int32 Index = 0; Index < GameActionCount; ++Index)
		{
			if (Id.Equals(ActionIds[Index], ESearchCase::CaseSensitive))
			{
				OutAction = static_cast<EGameAction>(Index);
				return true;
			}
		}
		return false;
	}

	bool IsSlotAvailable(EGameAction Action, int32 Slot)
	{
		if (!IsValidAction(Action) || Slot < 0 || Slot >= BindingSlotCount)
		{
			return false;
		}
		const bool bUsesSticks = Action <= EGameAction::MoveRight || Action >= EGameAction::CameraLeft;
		return !(bUsesSticks && IsGamepadSlot(Slot));
	}

	bool IsRequiredAction(EGameAction Action)
	{
		switch (Action)
		{
			case EGameAction::MoveForward:
			case EGameAction::MoveBack:
			case EGameAction::MoveLeft:
			case EGameAction::MoveRight:
			case EGameAction::Attack:
			case EGameAction::Dodge:
			case EGameAction::Interact:
			case EGameAction::Pause:
				return true;
			default:
				return false;
		}
	}

	EBindResult CheckBinding(
		const FInputBindings& Bindings, EGameAction Action, int32 Slot, const FString& Key, FBindingConflict* OutConflict)
	{
		if (!IsValidAction(Action) || Slot < 0 || Slot >= BindingSlotCount)
		{
			return EBindResult::InvalidSlot;
		}
		if (!IsSlotAvailable(Action, Slot))
		{
			return EBindResult::UnavailableSlot;
		}
		FActionBinding Trial = Bindings.Get(Action);
		Trial.Slots[Slot] = Key;
		const EBindResult Own = ValidateAction(Action, Trial);
		if (Own != EBindResult::Ok)
		{
			return Own;
		}
		FBindingConflict Holder;
		if (!Key.IsEmpty() && FindHolder(Bindings, Key, Action, Slot, Holder))
		{
			if (OutConflict)
			{
				*OutConflict = Holder;
			}
			return EBindResult::Conflict;
		}
		return EBindResult::Ok;
	}

	EBindResult SetBinding(
		FInputBindings& Bindings, EGameAction Action, int32 Slot, const FString& Key, EConflictPolicy Policy, FBindingConflict* OutConflict)
	{
		FBindingConflict Holder;
		const EBindResult Result = CheckBinding(Bindings, Action, Slot, Key, &Holder);
		if (Result == EBindResult::Conflict)
		{
			if (OutConflict)
			{
				*OutConflict = Holder;
			}
			if (Policy != EConflictPolicy::Swap)
			{
				return Result;
			}
			// The other action takes what this slot had (or loses its key if the slot was empty), if that stays valid.
			FInputBindings Trial = Bindings;
			Trial.GetMutable(Holder.Action).Slots[Holder.Slot] = Bindings.Get(Action).Slots[Slot];
			Trial.GetMutable(Action).Slots[Slot] = Key;
			const EBindResult Other = ValidateAction(Holder.Action, Trial.Get(Holder.Action));
			if (Other != EBindResult::Ok)
			{
				return Other;
			}
			Bindings = Trial;
			return EBindResult::Ok;
		}
		if (Result == EBindResult::Ok)
		{
			Bindings.GetMutable(Action).Slots[Slot] = Key;
		}
		return Result;
	}

	void RestoreDefaultAction(FInputBindings& Bindings, EGameAction Action)
	{
		if (IsValidAction(Action))
		{
			Bindings.GetMutable(Action) = DefaultBindingFor(Action);
		}
	}

	void RestoreDefaults(FInputBindings& Bindings)
	{
		for (int32 Index = 0; Index < GameActionCount; ++Index)
		{
			RestoreDefaultAction(Bindings, static_cast<EGameAction>(Index));
		}
	}

	bool IsActionBindingValid(EGameAction Action, const FActionBinding& Binding)
	{
		return IsValidAction(Action) && ValidateAction(Action, Binding) == EBindResult::Ok;
	}

	bool AreBindingsValid(const FInputBindings& Bindings)
	{
		for (int32 Index = 0; Index < GameActionCount; ++Index)
		{
			if (!IsActionBindingValid(static_cast<EGameAction>(Index), Bindings.Actions[Index]))
			{
				return false;
			}
		}
		return !HaveSharedKeys(Bindings);
	}

	FInputBindings SanitizeBindings(const FInputBindings& Bindings)
	{
		FInputBindings Clean = Bindings;
		for (int32 Index = 0; Index < GameActionCount; ++Index)
		{
			const EGameAction Action = static_cast<EGameAction>(Index);
			if (!IsActionBindingValid(Action, Clean.Get(Action)))
			{
				RestoreDefaultAction(Clean, Action);
			}
		}
		if (HaveSharedKeys(Clean))
		{
			RestoreDefaults(Clean);
		}
		return Clean;
	}

	FString SerializeActionBinding(const FActionBinding& Binding)
	{
		FString Text;
		for (int32 Slot = 0; Slot < BindingSlotCount; ++Slot)
		{
			if (Slot > 0)
			{
				Text.AppendChar(SlotSeparator);
			}
			Text += Binding.Slots[Slot];
		}
		return Text;
	}

	bool TryParseActionBinding(EGameAction Action, const FString& Text, FActionBinding& Out)
	{
		if (!IsValidAction(Action) || Text.Len() > BindingSlotCount * MaxKeyNameLength + (BindingSlotCount - 1))
		{
			return false;
		}
		FActionBinding Parsed;
		int32 Slot = 0;
		for (const TCHAR C : Text)
		{
			if (C == SlotSeparator)
			{
				++Slot;
				if (Slot >= BindingSlotCount)
				{
					return false;
				}
			}
			else
			{
				Parsed.Slots[Slot].AppendChar(C);
			}
		}
		if (Slot != BindingSlotCount - 1 || ValidateAction(Action, Parsed) != EBindResult::Ok)
		{
			return false;
		}
		Out = Parsed;
		return true;
	}
} // namespace Ceniza
