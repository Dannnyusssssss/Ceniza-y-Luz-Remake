#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** `key -> value` pairs of a settings text, before any type is checked. */
	using FValueMap = TMap<FString, FString>;

	namespace SettingsText
	{
		/** An int32 has at most 10 digits plus a sign. */
		inline constexpr int32 MaxIntChars = 11;
		/** Enough for any float this format writes. */
		inline constexpr int32 MaxFloatChars = 16;

		inline bool IsDigit(TCHAR C)
		{
			return C >= TEXT('0') && C <= TEXT('9');
		}

		/** Text made of normal characters and line breaks. Control characters mean binary garbage. */
		inline bool IsPlainText(const FString& Text)
		{
			for (const TCHAR C : Text)
			{
				const bool bControl = C < TEXT(' ') || C == 127;
				const bool bLineChar = C == TEXT('\n') || C == TEXT('\r') || C == TEXT('\t');
				if (bControl && !bLineChar)
				{
					return false;
				}
			}
			return true;
		}

		/** Whole decimal number with optional leading minus; nothing else (no spaces, no plus, no exponent). */
		inline bool TryParseInt(const FString& Text, int32& Out)
		{
			const int32 Length = Text.Len();
			const int32 Start = (Length > 0 && Text[0] == TEXT('-')) ? 1 : 0;
			if (Length - Start < 1 || Length > MaxIntChars)
			{
				return false;
			}
			for (int32 Index = Start; Index < Length; ++Index)
			{
				if (!IsDigit(Text[Index]))
				{
					return false;
				}
			}
			const int64 Value = FCString::Atoi64(*Text);
			if (Value < MIN_int32 || Value > MAX_int32)
			{
				return false;
			}
			Out = static_cast<int32>(Value);
			return true;
		}

		/** Decimal number with optional minus and at most one dot; no exponent, NaN or infinity. */
		inline bool TryParseFloat(const FString& Text, float& Out)
		{
			const int32 Length = Text.Len();
			if (Length < 1 || Length > MaxFloatChars)
			{
				return false;
			}
			const int32 Start = Text[0] == TEXT('-') ? 1 : 0;
			int32 Digits = 0;
			int32 Dots = 0;
			for (int32 Index = Start; Index < Length; ++Index)
			{
				if (IsDigit(Text[Index]))
				{
					++Digits;
				}
				else if (Text[Index] == TEXT('.'))
				{
					++Dots;
				}
				else
				{
					return false;
				}
			}
			if (Digits < 1 || Dots > 1)
			{
				return false;
			}
			Out = static_cast<float>(FCString::Atod(*Text));
			return FMath::IsFinite(Out);
		}

		inline bool TryParseBool(const FString& Text, bool& Out)
		{
			if (Text == TEXT("1") || Text.Equals(TEXT("true"), ESearchCase::IgnoreCase))
			{
				Out = true;
				return true;
			}
			if (Text == TEXT("0") || Text.Equals(TEXT("false"), ESearchCase::IgnoreCase))
			{
				Out = false;
				return true;
			}
			return false;
		}
	} // namespace SettingsText
} // namespace Ceniza
