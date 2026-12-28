#include "CenizaTextFormat.h"

namespace Ceniza
{
	namespace
	{
		constexpr int32 MaxMarkerNameLength = 24;
		constexpr const TCHAR* SeparatorOr = TEXT(" o ");
		constexpr const TCHAR* SeparatorComma = TEXT(", ");

		bool IsMarkerChar(TCHAR Char)
		{
			return FChar::IsAlnum(Char) || Char == TEXT('_');
		}

		const FMarkerValue* FindValue(TConstArrayView<FMarkerValue> Values, const FString& Name)
		{
			for (const FMarkerValue& Entry : Values)
			{
				if (Entry.Name == Name)
				{
					return &Entry;
				}
			}
			return nullptr;
		}

		bool TrimTrailing(FString& Text, const TCHAR* Separator)
		{
			if (Text.EndsWith(Separator, ESearchCase::CaseSensitive))
			{
				Text.LeftChopInline(FCString::Strlen(Separator));
				return true;
			}
			return false;
		}

		struct FHintRow
		{
			const TCHAR* TextKey;
			FKeyHintSource Sources[MaxKeyHints];
			int32 Count;
		};

		constexpr FKeyHintSource Src(EGameAction Action, int32 Offset = 0)
		{
			return FKeyHintSource{Action, Offset};
		}

		constexpr FKeyHintSource NoSource = {EGameAction::Count, 0};

		constexpr FHintRow OneKey(const TCHAR* TextKey, EGameAction Action)
		{
			return FHintRow{TextKey, {Src(Action), NoSource, NoSource, NoSource}, 1};
		}

		constexpr FHintRow TwoKeys(const TCHAR* TextKey, EGameAction First, int32 FirstOffset, EGameAction Second, int32 SecondOffset)
		{
			return FHintRow{TextKey, {Src(First, FirstOffset), Src(Second, SecondOffset), NoSource, NoSource}, 2};
		}

		// Texts that show keys and where each marker takes its key from.
		constexpr FHintRow HintRows[] = {
			FHintRow{TEXT("Controls.Move.Key"),
				{Src(EGameAction::MoveForward), Src(EGameAction::MoveLeft), Src(EGameAction::MoveBack), Src(EGameAction::MoveRight)}, 4},
			OneKey(TEXT("Controls.Walk.Key"), EGameAction::Walk),
			TwoKeys(TEXT("Controls.Camera.Key"), EGameAction::CameraLeft, 0, EGameAction::CameraRight, 0),
			TwoKeys(TEXT("Controls.Attack.Key"), EGameAction::Attack, 0, EGameAction::Attack, 1),
			OneKey(TEXT("Controls.Dodge.Key"), EGameAction::Dodge),
			OneKey(TEXT("Controls.Pulse.Key"), EGameAction::Pulse),
			OneKey(TEXT("Controls.Dash.Key"), EGameAction::Dash),
			OneKey(TEXT("Controls.Interact.Key"), EGameAction::Interact),
			OneKey(TEXT("Controls.LockOn.Key"), EGameAction::LockOn),
			OneKey(TEXT("Controls.Inventory.Key"), EGameAction::Inventory),
			TwoKeys(TEXT("Controls.Pause.Key"), EGameAction::Pause, 0, EGameAction::Pause, 1),
			OneKey(TEXT("Controls.Mute.Key"), EGameAction::Mute),
			TwoKeys(TEXT("Hud.LockedHint"), EGameAction::Pause, 0, EGameAction::Pause, 1),
			// The lock key: the first of the keyboard's (the middle mouse button) and of the gamepad's (the left trigger).
			OneKey(TEXT("Hud.LockOnHint"), EGameAction::LockOn),
			OneKey(TEXT("Hud.Pulse"), EGameAction::Pulse),
			OneKey(TEXT("Hud.Dash"), EGameAction::Dash),
			TwoKeys(TEXT("Dialogue.Hint"), EGameAction::Interact, 0, EGameAction::Interact, 1),
			OneKey(TEXT("Prompt.Key"), EGameAction::Interact),
			OneKey(TEXT("Inventory.AbilityName.Pulse"), EGameAction::Pulse),
			OneKey(TEXT("Inventory.AbilityName.Dash"), EGameAction::Dash),
			OneKey(TEXT("World.AbilityLearned.Pulse"), EGameAction::Pulse),
			OneKey(TEXT("World.AbilityLearned.Dash"), EGameAction::Dash),
			OneKey(TEXT("World.Guardian.Blocked"), EGameAction::Dash),
			OneKey(TEXT("World.Regent.Blocked"), EGameAction::Pulse),
			OneKey(TEXT("Objective.Torches"), EGameAction::Pulse),
			OneKey(TEXT("Objective.Prisms"), EGameAction::Pulse),
			OneKey(TEXT("Objective.Crack"), EGameAction::Dash),
			OneKey(TEXT("Objective.FortressBraziers"), EGameAction::Pulse),
			OneKey(TEXT("Sign.Bloques"), EGameAction::Interact),
			OneKey(TEXT("Sign.Antorchas"), EGameAction::Pulse),
			OneKey(TEXT("Sign.Prismas"), EGameAction::Pulse),
			OneKey(TEXT("Sign.Grieta"), EGameAction::Dash),
			OneKey(TEXT("Sign.Cristal"), EGameAction::Dash),
			OneKey(TEXT("Sign.FortalezaGrieta"), EGameAction::Dash),
			OneKey(TEXT("Sign.FortalezaBraseros"), EGameAction::Pulse),
		};
	} // namespace

	FString ReplaceMarkers(const FString& Template, TConstArrayView<FMarkerValue> Values, const FString& EmptyText)
	{
		FString Out;
		Out.Reserve(Template.Len() + 16);
		const int32 Length = Template.Len();
		int32 Index = 0;
		while (Index < Length)
		{
			const TCHAR Char = Template[Index];
			if (Char != TEXT('{'))
			{
				Out.AppendChar(Char);
				++Index;
				continue;
			}
			int32 End = Index + 1;
			while (End < Length && End - Index - 1 <= MaxMarkerNameLength && IsMarkerChar(Template[End]))
			{
				++End;
			}
			const bool bClosed = End < Length && Template[End] == TEXT('}') && End > Index + 1;
			const FString Name = bClosed ? Template.Mid(Index + 1, End - Index - 1) : FString();
			const FMarkerValue* Found = bClosed ? FindValue(Values, Name) : nullptr;
			if (!Found)
			{
				Out.AppendChar(Char);
				++Index;
				continue;
			}
			if (!Found->Value.IsEmpty())
			{
				Out += Found->Value;
			}
			else if (!TrimTrailing(Out, SeparatorOr) && !TrimTrailing(Out, SeparatorComma))
			{
				Out += EmptyText;
			}
			Index = End + 1;
		}
		return Out;
	}

	FString FormatDecimal(double Value, int32 MaxDecimals, const FString& Separator)
	{
		if (!FMath::IsFinite(Value))
		{
			return TEXT("0");
		}
		const int32 Decimals = FMath::Clamp(MaxDecimals, 0, 6);
		FString Text = FString::Printf(TEXT("%.*f"), Decimals, Value);
		if (Decimals > 0)
		{
			while (Text.EndsWith(TEXT("0")))
			{
				Text.LeftChopInline(1);
			}
			if (Text.EndsWith(TEXT(".")))
			{
				Text.LeftChopInline(1);
			}
		}
		if (Text == TEXT("-0"))
		{
			Text = TEXT("0");
		}
		return Text.Replace(TEXT("."), *Separator);
	}

	FString FormatWhole(int64 Value, const FString& GroupSeparator)
	{
		/** Spanish keeps four figures together. */
		constexpr int32 GroupFrom = 5;
		FString Digits = FString::Printf(TEXT("%lld"), Value);
		const bool bNegative = Digits.RemoveFromStart(TEXT("-"));
		if (Digits.Len() >= GroupFrom)
		{
			for (int32 At = Digits.Len() - 3; At > 0; At -= 3)
			{
				Digits.InsertAt(At, GroupSeparator);
			}
		}
		return bNegative ? TEXT("-") + Digits : Digits;
	}

	int32 GetKeyHintSources(const FString& TextKey, FKeyHintSource (&Out)[MaxKeyHints])
	{
		for (const FHintRow& Row : HintRows)
		{
			if (TextKey.Equals(Row.TextKey, ESearchCase::CaseSensitive))
			{
				for (int32 Index = 0; Index < Row.Count; ++Index)
				{
					Out[Index] = Row.Sources[Index];
				}
				return Row.Count;
			}
		}
		return 0;
	}

	FString FormatKeyHint(const FString& TextKey, const FString& Template, const FInputBindings& Bindings, bool bGamepad,
		TFunctionRef<FString(const FString&)> DisplayName, const FString& EmptyText)
	{
		FKeyHintSource Sources[MaxKeyHints];
		const int32 Count = GetKeyHintSources(TextKey, Sources);
		if (Count == 0)
		{
			return Template;
		}
		TArray<FMarkerValue, TInlineAllocator<MaxKeyHints>> Values;
		for (int32 Index = 0; Index < MaxKeyHints; ++Index)
		{
			FMarkerValue Value;
			Value.Name = Index == 0 ? FString(TEXT("Key")) : FString::Printf(TEXT("Key%d"), Index + 1);
			if (Index < Count)
			{
				const int32 Slot = (bGamepad ? KeyboardSlotCount : 0) + Sources[Index].SlotOffset;
				if (Slot < BindingSlotCount && Sources[Index].Action < EGameAction::Count)
				{
					const FString& Name = Bindings.Get(Sources[Index].Action).Slots[Slot];
					Value.Value = Name.IsEmpty() ? FString() : DisplayName(Name);
				}
			}
			Values.Add(MoveTemp(Value));
		}
		return ReplaceMarkers(Template, Values, EmptyText);
	}

	FName PlaceFormKey(FName NameKey, EPlaceForm Form)
	{
		FString Key = NameKey.ToString();
		if (!Key.RemoveFromEnd(TEXT(".Name"), ESearchCase::CaseSensitive))
		{
			return NameKey;
		}
		Key += Form == EPlaceForm::To ? TEXT(".To") : TEXT(".The");
		return FName(*Key);
	}
} // namespace Ceniza
