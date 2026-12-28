#include "CenizaDialogueText.h"

namespace Ceniza
{
	namespace
	{
		bool EndsSentence(const FString& Word)
		{
			int32 Last = Word.Len() - 1;
			// Closing marks after the stop belong to the sentence.
			while (Last >= 0 && (Word[Last] == TEXT('»') || Word[Last] == TEXT('"') || Word[Last] == TEXT('”') || Word[Last] == TEXT(')')))
			{
				--Last;
			}
			return Last >= 0 && (Word[Last] == TEXT('.') || Word[Last] == TEXT('!') || Word[Last] == TEXT('?') || Word[Last] == TEXT('…'));
		}

		/** Words laid into lines, a word never cut: one too long for a line takes its own. */
		TArray<FString> Wrap(TConstArrayView<FString> Words, TFunctionRef<bool(const FString&)> FitsLine)
		{
			TArray<FString> Lines;
			FString Line;
			for (const FString& Word : Words)
			{
				FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
				if (!Line.IsEmpty() && !FitsLine(Longer))
				{
					Lines.Add(MoveTemp(Line));
					Line = Word;
				}
				else
				{
					Line = MoveTemp(Longer);
				}
			}
			if (!Line.IsEmpty())
			{
				Lines.Add(MoveTemp(Line));
			}
			return Lines;
		}

		bool FitsPage(TConstArrayView<FString> Words, TFunctionRef<bool(const FString&)> FitsLine, const FPageRules& Rules)
		{
			int32 Chars = FMath::Max(Words.Num() - 1, 0);
			for (const FString& Word : Words)
			{
				Chars += Word.Len();
			}
			return Chars <= Rules.MaxChars && Wrap(Words, FitsLine).Num() <= Rules.MaxLines;
		}
	} // namespace

	int32 FTextPage::Length() const
	{
		int32 Total = 0;
		for (const FString& Line : Lines)
		{
			Total += Line.Len();
		}
		return Total;
	}

	FString FTextPage::Join() const
	{
		return FString::Join(Lines, TEXT(" "));
	}

	TArray<FTextPage> PaginateText(const FString& Text, TFunctionRef<bool(const FString&)> FitsLine, const FPageRules& Rules)
	{
		TArray<FString> Words;
		Text.ParseIntoArrayWS(Words);

		TArray<FTextPage> Pages;
		TArray<FString> Page;
		const auto Close = [&Pages, &Page, &FitsLine]()
		{
			if (!Page.IsEmpty())
			{
				Pages.AddDefaulted_GetRef().Lines = Wrap(Page, FitsLine);
				Page.Reset();
			}
		};

		int32 First = 0;
		while (First < Words.Num())
		{
			int32 End = First;
			while (End + 1 < Words.Num() && !EndsSentence(Words[End]))
			{
				++End;
			}
			const TConstArrayView<FString> Sentence(Words.GetData() + First, End - First + 1);
			First = End + 1;

			TArray<FString> Longer = Page;
			Longer.Append(Sentence.GetData(), Sentence.Num());
			if (FitsPage(Longer, FitsLine, Rules))
			{
				Page = MoveTemp(Longer);
				continue;
			}
			Close();
			for (const FString& Word : Sentence)
			{
				Page.Add(Word);
				if (Page.Num() > 1 && !FitsPage(Page, FitsLine, Rules))
				{
					Page.Pop();
					Close();
					Page.Add(Word);
				}
			}
		}
		Close();
		return Pages;
	}

	double RevealSpeed(EDialogueSpeed Speed, bool bReduceMotion, const FDialogueTiming& Timing)
	{
		if (bReduceMotion || Speed == EDialogueSpeed::Instant)
		{
			return 0.0;
		}
		return Speed == EDialogueSpeed::Slow ? Timing.SlowCharsPerSecond : Timing.NormalCharsPerSecond;
	}

	void FPagedText::Start(TArray<FTextPage> InPages, double InCharsPerSecond, double Now)
	{
		Pages = MoveTemp(InPages);
		CharsPerSecond = InCharsPerSecond;
		StartedAt = Now;
		Index = 0;
		bWhole = false;
	}

	int32 FPagedText::GetShown(double Now) const
	{
		const FTextPage* Page = GetPage();
		if (!Page)
		{
			return 0;
		}
		const int32 Length = Page->Length();
		if (bWhole || CharsPerSecond <= 0.0)
		{
			return Length;
		}
		return static_cast<int32>(FMath::Clamp((Now - StartedAt) * CharsPerSecond, 0.0, static_cast<double>(Length)));
	}

	bool FPagedText::IsComplete(double Now) const
	{
		const FTextPage* Page = GetPage();
		return !Page || GetShown(Now) >= Page->Length();
	}

	EPageStep FPagedText::Confirm(double Now)
	{
		if (!IsComplete(Now))
		{
			bWhole = true;
			return EPageStep::Completed;
		}
		if (!IsLastPage())
		{
			++Index;
			StartedAt = Now;
			bWhole = false;
			return EPageStep::NextPage;
		}
		return EPageStep::Finished;
	}
} // namespace Ceniza
