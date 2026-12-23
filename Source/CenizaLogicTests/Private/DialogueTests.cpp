#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaWorldTest;

CENIZA_WORLD_TEST(FDialogueStateTest, "CenizaYLuz.Logic.Dialogue.StateFollowsTheStory")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TArray<FName> Opened;
	TestTrue(TEXT("Before the Blade"), DialogueStateFor(Progress) == EDialogueState::Before);
	SetStoryFlag(Progress, Catalog, StoryFlags::BladeTaken, Opened);
	TestTrue(TEXT("After"), DialogueStateFor(Progress) == EDialogueState::After);
	SetStoryFlag(Progress, Catalog, StoryFlags::GameCompleted, Opened);
	TestTrue(TEXT("Finished wins"), DialogueStateFor(Progress) == EDialogueState::Finished);
	return true;
}

CENIZA_WORLD_TEST(FDialogueOrderTest, "CenizaYLuz.Logic.Dialogue.LinesInOrderWithSpeaker")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TArray<FSpokenLine> Lines;
	DialogueFor(Progress, Catalog, TEXT("Elder"), Lines);
	TestEqual(TEXT("Two lines"), Lines.Num(), 2);
	TestTrue(TEXT("The villager first"), Lines[0].Speaker == FName(TEXT("Elder")));
	TestTrue(TEXT("Then the player"), Lines[1].Speaker == DialogueIds::Player);
	TestTrue(TEXT("Alba's text"), Lines[1].TextKey == FName(TEXT("Before2.Alba")));
	return true;
}

CENIZA_WORLD_TEST(FDialogueTwinTest, "CenizaYLuz.Logic.Dialogue.EachTwinHasItsTexts")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Ciro"));
	TArray<FSpokenLine> Lines;
	DialogueFor(Progress, Catalog, TEXT("Elder"), Lines);
	TestTrue(TEXT("Ciro's text"), Lines[1].TextKey == FName(TEXT("Before2.Ciro")));
	Progress.Flags.Add(StoryFlags::GameCompleted);
	DialogueFor(Progress, Catalog, TEXT("Elder"), Lines);
	TestTrue(TEXT("At the end too"), Lines.Num() == 1 && Lines[0].TextKey == FName(TEXT("Done.Ciro")));
	return true;
}

CENIZA_WORLD_TEST(FDialogueCursorTest, "CenizaYLuz.Logic.Dialogue.MovesOnlyWhenAsked")
{
	const FGameCatalog Catalog = MakeCatalog();
	TArray<FSpokenLine> Lines;
	DialogueFor(NewProgress(Catalog, TEXT("Alba")), Catalog, TEXT("Elder"), Lines);
	FDialogueCursor Cursor;
	TestNull(TEXT("Nothing before starting"), Cursor.GetCurrent());
	Cursor.Start(Lines);
	TestEqual(TEXT("First line"), Cursor.GetIndex(), 0);
	TestTrue(TEXT("There is another"), Cursor.Advance());
	TestFalse(TEXT("No more"), Cursor.Advance());
	TestNull(TEXT("Over"), Cursor.GetCurrent());
	TestFalse(TEXT("Stays over"), Cursor.Advance());
	TestEqual(TEXT("Does not run past the end"), Cursor.GetIndex(), 2);
	return true;
}

CENIZA_WORLD_TEST(FDialogueUnknownTest, "CenizaYLuz.Logic.Dialogue.UnknownVillagerSaysNothing")
{
	const FGameCatalog Catalog = MakeCatalog();
	TArray<FSpokenLine> Lines = {{TEXT("Old"), TEXT("Old")}};
	DialogueFor(NewProgress(Catalog, TEXT("Alba")), Catalog, TEXT("Ghost"), Lines);
	TestEqual(TEXT("Emptied"), Lines.Num(), 0);
	EDialogueState State = EDialogueState::Before;
	TestTrue(TEXT("After parses"), ParseDialogueState(TEXT("After"), State) && State == EDialogueState::After);
	TestFalse(TEXT("Unknown state"), ParseDialogueState(TEXT("Later"), State));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
