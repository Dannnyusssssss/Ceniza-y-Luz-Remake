#include "CenizaDialogueText.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	/** A made-up measure: a line holds this many characters. */
	auto Width(int32 Chars)
	{
		return [Chars](const FString& Line) { return Line.Len() <= Chars; };
	}

	/** The longest sign of the game, with its key put in. */
	const TCHAR* const BlocksSign =
		TEXT("El bloque pesa, pero cede. Colócate detrás, pulsa E y llévalo hasta la plataforma que brilla. Si se atasca, la piedra de la ")
			TEXT("entrada lo devuelve a su sitio.");

	FString AllOf(const TArray<FTextPage>& Pages)
	{
		TArray<FString> Parts;
		for (const FTextPage& Page : Pages)
		{
			Parts.Add(Page.Join());
		}
		return FString::Join(Parts, TEXT(" "));
	}

	bool IsWholeWords(const FString& Text, const TArray<FTextPage>& Pages)
	{
		TArray<FString> Words;
		Text.ParseIntoArrayWS(Words);
		for (const FTextPage& Page : Pages)
		{
			for (const FString& Line : Page.Lines)
			{
				TArray<FString> Parts;
				Line.ParseIntoArrayWS(Parts);
				for (const FString& Part : Parts)
				{
					if (!Words.Contains(Part))
					{
						return false;
					}
				}
			}
		}
		return true;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDialoguePagesLongSignTest, "CenizaYLuz.Logic.DialogueText.LongSignTakesTwoPages", CENIZA_LOGIC_TEST_FLAGS)
bool FDialoguePagesLongSignTest::RunTest(const FString& Parameters)
{
	const FString Text = BlocksSign;
	// Lines of the three text sizes.
	for (const int32 Chars : {84, 64, 50})
	{
		const TArray<FTextPage> Pages = PaginateText(Text, Width(Chars));
		TestEqual(FString::Printf(TEXT("Two pages at %d per line"), Chars), Pages.Num(), 2);
		TestEqual(TEXT("Nothing is lost"), AllOf(Pages), Text);
		TestTrue(TEXT("No word is cut"), IsWholeWords(Text, Pages));
		for (const FTextPage& Page : Pages)
		{
			TestTrue(TEXT("At most 140 characters"), Page.Join().Len() <= 140);
			TestTrue(TEXT("At most three lines"), Page.Lines.Num() <= 3);
			for (const FString& Line : Page.Lines)
			{
				TestTrue(TEXT("Each line fits"), Line.Len() <= Chars);
			}
		}
		if (Pages.Num() == 2)
		{
			TestTrue(TEXT("The cut falls between sentences"), Pages[0].Join().EndsWith(TEXT("brilla.")));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDialoguePagesCutsTest, "CenizaYLuz.Logic.DialogueText.CutsByWordWhenASentenceIsTooLong", CENIZA_LOGIC_TEST_FLAGS)
bool FDialoguePagesCutsTest::RunTest(const FString& Parameters)
{
	TArray<FString> Words;
	for (int32 Index = 0; Index < 60; ++Index)
	{
		Words.Add(FString::Printf(TEXT("palabra%02d"), Index));
	}
	const FString Text = FString::Join(Words, TEXT(" "));
	const TArray<FTextPage> Pages = PaginateText(Text, Width(40));
	TestTrue(TEXT("Several pages"), Pages.Num() > 3);
	TestEqual(TEXT("Nothing is lost"), AllOf(Pages), Text);
	TestTrue(TEXT("No word is cut"), IsWholeWords(Text, Pages));
	for (const FTextPage& Page : Pages)
	{
		TestTrue(TEXT("Within the page"), Page.Join().Len() <= 140 && Page.Lines.Num() <= 3);
	}

	TestEqual(TEXT("No text, no pages"), PaginateText(FString(), Width(40)).Num(), 0);
	const TArray<FTextPage> Huge = PaginateText(TEXT("uno supercalifragilisticoespialidoso dos"), Width(10));
	TestEqual(
		TEXT("A word too long for a line keeps whole on its own"), Huge[0].Lines[1], FString(TEXT("supercalifragilisticoespialidoso")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDialogueRevealTest, "CenizaYLuz.Logic.DialogueText.ConfirmCompletesThenMovesOn", CENIZA_LOGIC_TEST_FLAGS)
bool FDialogueRevealTest::RunTest(const FString& Parameters)
{
	const FDialogueTiming Timing;
	TestEqual(TEXT("Normal"), RevealSpeed(EDialogueSpeed::Normal, false), Timing.NormalCharsPerSecond);
	TestEqual(TEXT("Slow"), RevealSpeed(EDialogueSpeed::Slow, false), Timing.SlowCharsPerSecond);
	TestEqual(TEXT("Instant"), RevealSpeed(EDialogueSpeed::Instant, false), 0.0);
	TestEqual(TEXT("Reduce motion is instant"), RevealSpeed(EDialogueSpeed::Slow, true), 0.0);

	TArray<FTextPage> Pages;
	Pages.AddDefaulted_GetRef().Lines = {TEXT("0123456789"), TEXT("0123456789")};
	Pages.AddDefaulted_GetRef().Lines = {TEXT("abcde")};
	FPagedText Reading;
	Reading.Start(Pages, 10.0, 100.0);
	TestEqual(TEXT("Nothing yet"), Reading.GetShown(100.0), 0);
	TestEqual(TEXT("It appears with time"), Reading.GetShown(100.5), 5);
	TestFalse(TEXT("Half way"), Reading.IsComplete(101.0));
	TestTrue(TEXT("First press completes"), Reading.Confirm(101.0) == EPageStep::Completed);
	TestEqual(TEXT("All of it"), Reading.GetShown(101.0), 20);
	TestEqual(TEXT("Still the first page"), Reading.GetIndex(), 0);
	TestEqual(TEXT("An hour later it has not moved on"), Reading.GetShown(3700.0), 20);
	TestEqual(TEXT("Still the first page later"), Reading.GetIndex(), 0);
	TestTrue(TEXT("Second press moves on"), Reading.Confirm(101.1) == EPageStep::NextPage);
	TestEqual(TEXT("The next page starts from nothing"), Reading.GetShown(101.1), 0);
	TestTrue(TEXT("Read to its end by itself"), Reading.IsComplete(102.0));
	TestTrue(TEXT("Still waiting for the player"), Reading.IsLastPage());
	TestTrue(TEXT("Then it is over"), Reading.Confirm(102.0) == EPageStep::Finished);

	Reading.Start(Pages, 0.0, 5.0);
	TestTrue(TEXT("Instant: whole at once"), Reading.IsComplete(5.0));
	TestTrue(TEXT("And one press moves on"), Reading.Confirm(5.0) == EPageStep::NextPage);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
