#include "CenizaTestFlags.h"
#include "CenizaUiLayout.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUiScaleTest, "CenizaYLuz.Logic.Ui.Scale", CENIZA_LOGIC_TEST_FLAGS)
bool FUiScaleTest::RunTest(const FString& Parameters)
{
	TestNearlyEqual(TEXT("1080p"), GetUiScale(1920, 1080), 1.0f, 0.001f);
	TestNearlyEqual(TEXT("1440p"), GetUiScale(2560, 1440), 1.333f, 0.001f);
	TestNearlyEqual(TEXT("4K"), GetUiScale(3840, 2160), 2.0f, 0.001f);
	TestNearlyEqual(TEXT("The short side rules on a tall window"), GetUiScale(1080, 1920), 1.0f, 0.001f);
	TestNearlyEqual(TEXT("Ultrawide"), GetUiScale(3440, 1440), 1.333f, 0.001f);
	TestNearlyEqual(TEXT("720p stops at the floor"), GetUiScale(1280, 720), UiMinScale, 0.001f);
	TestNearlyEqual(TEXT("The floor starts around 982"), GetUiScale(1920, 982), UiMinScale, 0.001f);

	TestNearlyEqual(TEXT("A 16:9 screen is all menu"), GetMenuWidth(1920.0f, 1080.0f), 1920.0f, 0.1f);
	TestNearlyEqual(TEXT("Ultrawide menus keep 16:9"), GetMenuWidth(2560.0f, 1080.0f), 1920.0f, 0.1f);
	TestNearlyEqual(TEXT("A narrow window keeps its width"), GetMenuWidth(1440.0f, 1080.0f), 1440.0f, 0.1f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUiStepFocusTest, "CenizaYLuz.Logic.Ui.StepFocus", CENIZA_LOGIC_TEST_FLAGS)
bool FUiStepFocusTest::RunTest(const FString& Parameters)
{
	const auto All = [](int32) { return true; };
	TestEqual(TEXT("Down"), StepFocus(0, 1, 3, true, All), 1);
	TestEqual(TEXT("A list wraps at the end"), StepFocus(2, 1, 3, true, All), 0);
	TestEqual(TEXT("And at the start"), StepFocus(0, -1, 3, true, All), 2);
	TestEqual(TEXT("A grid does not"), StepFocus(2, 1, 3, false, All), 2);
	TestEqual(TEXT("Alone"), StepFocus(0, 1, 1, true, All), 0);
	TestEqual(TEXT("Empty"), StepFocus(0, 1, 0, true, All), 0);

	const auto NotOne = [](int32 Index) { return Index != 1; };
	TestEqual(TEXT("Skips the unusable"), StepFocus(0, 1, 3, true, NotOne), 2);
	TestEqual(TEXT("Stays when nothing is usable"), StepFocus(1, 1, 3, true, [](int32) { return false; }), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUiNearestFocusTest, "CenizaYLuz.Logic.Ui.NearestFocus", CENIZA_LOGIC_TEST_FLAGS)
bool FUiNearestFocusTest::RunTest(const FString& Parameters)
{
	const auto All = [](int32) { return true; };
	TestEqual(TEXT("Itself"), NearestFocus(2, 5, All), 2);
	TestEqual(TEXT("Past the end: the last one"), NearestFocus(7, 5, All), 4);
	TestEqual(TEXT("Gone: the one after"), NearestFocus(2, 5, [](int32 Index) { return Index != 2; }), 3);
	TestEqual(TEXT("Nothing after: the one before"), NearestFocus(2, 5, [](int32 Index) { return Index < 2; }), 1);
	TestEqual(TEXT("None usable"), NearestFocus(2, 5, [](int32) { return false; }), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("Empty list"), NearestFocus(0, 0, All), static_cast<int32>(INDEX_NONE));
	return true;
}

#endif
