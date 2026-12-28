#include "CenizaNoticeQueue.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	FString LineAt(const FNoticeQueue& Queue, int32 Index, double Now)
	{
		const FText* Text = Queue.Find(Index, Now);
		return Text ? Text->ToString() : FString();
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNoticeQueueRepeatedTest, "CenizaYLuz.Logic.Notices.RepeatedRenews", CENIZA_LOGIC_TEST_FLAGS)
bool FNoticeQueueRepeatedTest::RunTest(const FString& Parameters)
{
	// Resting twice at a beacon said the same words twice, one over the other.
	const FText Rest = FText::FromString(TEXT("You rest"));
	FNoticeQueue Queue;
	Queue.Add(Rest, 6.0, 10.0);
	Queue.Add(Rest, 6.0, 11.0);
	TestEqual(TEXT("Once on screen"), Queue.Num(11.0), 1);
	TestEqual(TEXT("Still up after the first one would have gone"), Queue.Num(16.5), 1);
	TestEqual(TEXT("Gone six seconds after the last time"), Queue.Num(17.0), 0);

	// A shorter repeat never cuts what is up.
	Queue.Add(Rest, 6.0, 20.0);
	Queue.Add(Rest, 1.0, 20.0);
	TestEqual(TEXT("The longer wait stays"), Queue.Num(25.0), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNoticeQueueRoomTest, "CenizaYLuz.Logic.Notices.Room", CENIZA_LOGIC_TEST_FLAGS)
bool FNoticeQueueRoomTest::RunTest(const FString& Parameters)
{
	const FText First = FText::FromString(TEXT("First"));
	const FText Second = FText::FromString(TEXT("Second"));
	const FText Third = FText::FromString(TEXT("Third"));

	FNoticeQueue Queue;
	Queue.Add(First, 3.0, 0.0);
	Queue.Add(Second, 6.0, 0.0);
	TestEqual(TEXT("Two different ones stand together"), Queue.Num(1.0), 2);
	TestEqual(TEXT("Oldest first"), LineAt(Queue, 0, 1.0), FString(TEXT("First")));
	TestEqual(TEXT("Then the next"), LineAt(Queue, 1, 1.0), FString(TEXT("Second")));
	TestTrue(TEXT("No third line"), Queue.Find(2, 1.0) == nullptr);

	TestEqual(TEXT("A message whose time is over is not there"), Queue.Num(4.0), 1);
	TestEqual(TEXT("The line that is left moves up"), LineAt(Queue, 0, 4.0), FString(TEXT("Second")));
	Queue.Add(Third, 3.0, 4.0);
	TestEqual(TEXT("The expired one took no room: nothing was pushed out"), LineAt(Queue, 0, 4.0), FString(TEXT("Second")));
	TestEqual(TEXT("The new one is below"), LineAt(Queue, 1, 4.0), FString(TEXT("Third")));

	Queue.Add(First, 3.0, 4.5);
	TestEqual(TEXT("With no room the oldest goes"), LineAt(Queue, 0, 4.5), FString(TEXT("Third")));
	TestEqual(TEXT("And the new one comes"), LineAt(Queue, 1, 4.5), FString(TEXT("First")));
	Queue.Add(Third, 3.0, 5.0);
	TestEqual(TEXT("A repeat pushes nothing out"), LineAt(Queue, 1, 5.0), FString(TEXT("First")));
	TestEqual(TEXT("Still two"), Queue.Num(5.0), 2);

	Queue.Reset();
	TestEqual(TEXT("Emptied"), Queue.Num(5.0), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNoticeQueueNewestTest, "CenizaYLuz.Logic.Notices.NewestWhereOnlyOneFits", CENIZA_LOGIC_TEST_FLAGS)
bool FNoticeQueueNewestTest::RunTest(const FString& Parameters)
{
	const FText First = FText::FromString(TEXT("First"));
	const FText Second = FText::FromString(TEXT("Second"));
	FNoticeQueue Queue;
	TestTrue(TEXT("Nothing to say"), Queue.FindNewest(0.0) == nullptr);
	Queue.Add(First, 6.0, 0.0);
	Queue.Add(Second, 6.0, 1.0);
	TestEqual(TEXT("The last one said"), Queue.FindNewest(2.0)->ToString(), FString(TEXT("Second")));
	Queue.Add(First, 6.0, 3.0);
	TestEqual(TEXT("Said again, it is the last"), Queue.FindNewest(4.0)->ToString(), FString(TEXT("First")));
	TestTrue(TEXT("Gone with its time"), Queue.FindNewest(20.0) == nullptr);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
