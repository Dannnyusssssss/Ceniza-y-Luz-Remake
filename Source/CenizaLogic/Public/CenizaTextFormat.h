#pragma once

#include "CoreMinimal.h"

#include "CenizaInputBindings.h"

namespace Ceniza
{
	/** One named value for a `{Name}` marker in a text. */
	struct FMarkerValue
	{
		FString Name;
		FString Value;
	};

	/**
	 * Replaces `{Name}` markers in Template with their values. A marker with no entry in Values (for example `{0}`) is
	 * left as it is. A marker whose value is empty is removed together with the separator before it (" o " or ", "), so
	 * "{Key} o {Key2}" with nothing in Key2 reads "Key"; if there is no separator, EmptyText takes its place.
	 */
	CENIZALOGIC_API FString ReplaceMarkers(const FString& Template, TConstArrayView<FMarkerValue> Values, const FString& EmptyText);

	/**
	 * A number as text with at most MaxDecimals decimals (rounded, trailing zeros dropped) and the decimal separator the texts say
	 * ("," in Spanish), never the machine's own. Not a number gives "0".
	 */
	CENIZALOGIC_API FString FormatDecimal(double Value, int32 MaxDecimals, const FString& Separator);

	/**
	 * A whole number as the texts write it: all its digits up to 9999 and, from 10 000 on, groups of three with
	 * GroupSeparator. Never the machine's own grouping.
	 */
	CENIZALOGIC_API FString FormatWhole(int64 Value, const FString& GroupSeparator);

	/** How the name of a place is written inside a sentence: after "go" (with its preposition) or with its article alone. */
	enum class EPlaceForm : uint8
	{
		To,
		The,
	};

	/**
	 * The text key of a place's name in one of those forms, from the key of its name: "Zone.Bosque.Name" gives
	 * "Zone.Bosque.To" or "Zone.Bosque.The". A key that does not end in ".Name" comes back as it is.
	 */
	CENIZALOGIC_API FName PlaceFormKey(FName NameKey, EPlaceForm Form);

	/** Where one `{Key}` marker takes its key from: an action and the slot within the device (0 first, 1 second). */
	struct FKeyHintSource
	{
		EGameAction Action = EGameAction::Count;
		int32 SlotOffset = 0;
	};

	/** The most keys one text can show (`{Key}` to `{Key4}`). */
	inline constexpr int32 MaxKeyHints = 4;

	/**
	 * Which actions feed `{Key}`, `{Key2}`... of a text (String Table key such as "Controls.Attack.Key" or "Hud.Pulse").
	 * Returns how many (0 if the text key is not one that shows keys); Out gets the first ones in order.
	 */
	CENIZALOGIC_API int32 GetKeyHintSources(const FString& TextKey, FKeyHintSource (&Out)[MaxKeyHints]);

	/**
	 * The one place that puts the player's current keys into a text. Template is the text's source; the keys come from the
	 * bindings of the device in use (gamepad or keyboard) and DisplayName turns an engine key name (`LeftShift`) into what
	 * the player sees. Texts with no key markers come back unchanged.
	 */
	CENIZALOGIC_API FString FormatKeyHint(const FString& TextKey, const FString& Template, const FInputBindings& Bindings, bool bGamepad,
		TFunctionRef<FString(const FString&)> DisplayName, const FString& EmptyText);
} // namespace Ceniza
