#pragma once

#include "CoreMinimal.h"

#include "CenizaSettings.h"

/*
 * A conversation or a sign on screen: its text cut into pages, appearing letter by letter, and what Confirm does with it. It
 * never moves on by itself: time only shows more of the page. The clock and the measure of a line are given by the caller.
 */
namespace Ceniza
{
	/** The most a page holds. */
	struct FPageRules
	{
		int32 MaxChars = 140;
		int32 MaxLines = 3;
	};

	/** One page, already broken into its lines, so nothing moves while it appears. */
	struct FTextPage
	{
		TArray<FString> Lines;

		/** Characters of the lines: what appears one by one. */
		CENIZALOGIC_API int32 Length() const;
		/** The page as one string, its lines joined by spaces. */
		CENIZALOGIC_API FString Join() const;
	};

	/**
	 * Cuts Text into pages: whole sentences while they fit and, in a sentence too long for a page, whole words; never inside
	 * a word. FitsLine says if a line fits its width. No word is lost.
	 */
	CENIZALOGIC_API TArray<FTextPage> PaginateText(
		const FString& Text, TFunctionRef<bool(const FString&)> FitsLine, const FPageRules& Rules = FPageRules());

	/** Characters per second of the two progressive speeds. */
	struct FDialogueTiming
	{
		double SlowCharsPerSecond = 30.0;
		double NormalCharsPerSecond = 60.0;
	};

	/** Characters per second for the player's setting; 0 is all at once ("Instant", and always with "Reduce motion"). */
	CENIZALOGIC_API double RevealSpeed(EDialogueSpeed Speed, bool bReduceMotion, const FDialogueTiming& Timing = FDialogueTiming());

	/** What a Confirm did. */
	enum class EPageStep : uint8
	{
		/** The page that was appearing is now whole. */
		Completed,
		NextPage,
		/** There was nothing left: whoever shows the text moves on. */
		Finished,
	};

	/** The pages of one text being read. */
	class CENIZALOGIC_API FPagedText
	{
	public:
		void Start(TArray<FTextPage> InPages, double InCharsPerSecond, double Now);

		const FTextPage* GetPage() const { return Pages.IsValidIndex(Index) ? &Pages[Index] : nullptr; }
		int32 GetIndex() const { return Index; }
		int32 Num() const { return Pages.Num(); }
		bool IsLastPage() const { return Index + 1 >= Pages.Num(); }

		/** Characters of the page on screen at this moment. */
		int32 GetShown(double Now) const;
		bool IsComplete(double Now) const;

		/** The one thing that moves it on. */
		EPageStep Confirm(double Now);

	private:
		TArray<FTextPage> Pages;
		double CharsPerSecond = 0.0;
		double StartedAt = 0.0;
		int32 Index = 0;
		bool bWhole = false;
	};
} // namespace Ceniza
