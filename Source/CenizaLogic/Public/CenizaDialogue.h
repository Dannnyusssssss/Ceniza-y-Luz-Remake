#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** How far the adventure is, as the villagers see it. */
	enum class EDialogueState : uint8
	{
		/** Before taking the Blade of Light. */
		Before,
		After,
		/** The sibling is back. */
		Finished,
	};

	/** One row of Data/Dialogues.csv. */
	struct FDialogueLine
	{
		FName Npc;
		EDialogueState State = EDialogueState::Before;
		/** Order within the conversation. */
		int32 Line = 0;
		/** The villager or DialogueIds::Player. */
		FName Speaker;
		FName TextKeyAlba;
		FName TextKeyCiro;
	};

	namespace DialogueIds
	{
		/** Speaker of the lines the chosen twin says. */
		CENIZALOGIC_API extern const FName Player;
	} // namespace DialogueIds

	/** A line as it is shown: who says it and which text, already chosen for the twin being played. */
	struct FSpokenLine
	{
		FName Speaker;
		FName TextKey;
	};

	CENIZALOGIC_API bool ParseDialogueState(const FString& Text, EDialogueState& Out);

	/** The lines of a villager for a state, in order, with the texts of the chosen twin. */
	CENIZALOGIC_API void SelectDialogue(
		TConstArrayView<FDialogueLine> Lines, FName Npc, EDialogueState State, FName Character, TArray<FSpokenLine>& Out);

	/** A conversation in progress. It only moves when the player asks, never with time. */
	class CENIZALOGIC_API FDialogueCursor
	{
	public:
		void Start(TArray<FSpokenLine> InLines);

		/** The line on screen; null when the conversation is over or empty. */
		const FSpokenLine* GetCurrent() const { return Lines.IsValidIndex(Index) ? &Lines[Index] : nullptr; }

		/** Goes to the next line. False when there are no more. */
		bool Advance();

		int32 Num() const { return Lines.Num(); }

		int32 GetIndex() const { return Index; }

	private:
		TArray<FSpokenLine> Lines;
		int32 Index = 0;
	};
} // namespace Ceniza
