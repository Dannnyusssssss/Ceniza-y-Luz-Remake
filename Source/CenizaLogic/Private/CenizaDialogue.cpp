#include "CenizaDialogue.h"

#include "Algo/Sort.h"

namespace Ceniza
{
	namespace
	{
		/** The twin whose column is TextKeyCiro; any other reads TextKeyAlba. */
		const FName SecondTwin(TEXT("Ciro"));
	} // namespace

	namespace DialogueIds
	{
		const FName Player(TEXT("Player"));
	} // namespace DialogueIds

	bool ParseDialogueState(const FString& Text, EDialogueState& Out)
	{
		if (Text.Equals(TEXT("Before"), ESearchCase::CaseSensitive))
		{
			Out = EDialogueState::Before;
		}
		else if (Text.Equals(TEXT("After"), ESearchCase::CaseSensitive))
		{
			Out = EDialogueState::After;
		}
		else if (Text.Equals(TEXT("Finished"), ESearchCase::CaseSensitive))
		{
			Out = EDialogueState::Finished;
		}
		else
		{
			return false;
		}
		return true;
	}

	void SelectDialogue(TConstArrayView<FDialogueLine> Lines, FName Npc, EDialogueState State, FName Character, TArray<FSpokenLine>& Out)
	{
		TArray<const FDialogueLine*> Chosen;
		for (const FDialogueLine& Line : Lines)
		{
			if (Line.Npc == Npc && Line.State == State)
			{
				Chosen.Add(&Line);
			}
		}
		Algo::SortBy(Chosen, [](const FDialogueLine* Line) { return Line->Line; });

		Out.Reset(Chosen.Num());
		for (const FDialogueLine* Line : Chosen)
		{
			Out.Add({Line->Speaker, Character == SecondTwin ? Line->TextKeyCiro : Line->TextKeyAlba});
		}
	}

	void FDialogueCursor::Start(TArray<FSpokenLine> InLines)
	{
		Lines = MoveTemp(InLines);
		Index = 0;
	}

	bool FDialogueCursor::Advance()
	{
		if (Index < Lines.Num())
		{
			++Index;
		}
		return Index < Lines.Num();
	}
} // namespace Ceniza
