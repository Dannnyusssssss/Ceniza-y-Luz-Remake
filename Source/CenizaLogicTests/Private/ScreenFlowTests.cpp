#include "CenizaScreenFlow.h"
#include "CenizaSettingsChoices.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenFlowOrderTest, "CenizaYLuz.Logic.Screens.Order", CENIZA_LOGIC_TEST_FLAGS)
bool FScreenFlowOrderTest::RunTest(const FString& Parameters)
{
	FScreenFlow Flow;
	Flow.Begin(false);
	TestEqual(TEXT("Starts at the notice"), Flow.Get(), EScreen::Notice);
	TestTrue(TEXT("A menu is up"), Flow.IsMenuUp());
	TestFalse(TEXT("The notice has no back"), Flow.Back());
	TestFalse(TEXT("No pause in a menu"), Flow.Pause());
	TestFalse(TEXT("No settings from the notice"), Flow.OpenSettings());

	TestTrue(TEXT("Notice to start"), Flow.Advance());
	TestEqual(TEXT("Start"), Flow.Get(), EScreen::Start);
	TestFalse(TEXT("The start screen has no back"), Flow.Back());
	TestTrue(TEXT("Start to the choice"), Flow.Advance());
	TestEqual(TEXT("Select"), Flow.Get(), EScreen::Select);
	TestTrue(TEXT("Back to the start"), Flow.Back());
	TestEqual(TEXT("Start again"), Flow.Get(), EScreen::Start);
	TestTrue(TEXT("Forward again"), Flow.Advance());
	TestTrue(TEXT("Character chosen: playing"), Flow.Advance());
	TestEqual(TEXT("Playing"), Flow.Get(), EScreen::Playing);
	TestFalse(TEXT("No menu in the game"), Flow.IsMenuUp());
	TestFalse(TEXT("Nothing to advance in the game"), Flow.Advance());
	TestFalse(TEXT("Nothing to go back to in the game"), Flow.Back());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenFlowLaterStartTest, "CenizaYLuz.Logic.Screens.NoticeOnlyOnTheFirstStart", CENIZA_LOGIC_TEST_FLAGS)
bool FScreenFlowLaterStartTest::RunTest(const FString& Parameters)
{
	FScreenFlow Flow;
	Flow.Begin(false, true);
	TestEqual(TEXT("With the notice already accepted the title comes first"), Flow.Get(), EScreen::Start);
	TestTrue(TEXT("From there the choice"), Flow.Advance());
	TestEqual(TEXT("Select"), Flow.Get(), EScreen::Select);

	// Clearing the data starts over: the whole notice again.
	Flow.Begin(false, false);
	TestEqual(TEXT("Not accepted: the notice"), Flow.Get(), EScreen::Notice);
	Flow.Begin(true, true);
	TestEqual(TEXT("A shortcut start goes straight in either way"), Flow.Get(), EScreen::Playing);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenFlowPauseTest, "CenizaYLuz.Logic.Screens.PauseAndSettings", CENIZA_LOGIC_TEST_FLAGS)
bool FScreenFlowPauseTest::RunTest(const FString& Parameters)
{
	FScreenFlow Flow;
	Flow.Begin(true);
	TestEqual(TEXT("A shortcut start goes straight in"), Flow.Get(), EScreen::Playing);
	TestFalse(TEXT("No settings while playing"), Flow.OpenSettings());

	TestTrue(TEXT("Pause"), Flow.Pause());
	TestEqual(TEXT("Paused"), Flow.Get(), EScreen::Paused);
	TestFalse(TEXT("Cannot pause twice"), Flow.Pause());
	TestTrue(TEXT("Settings from the pause menu"), Flow.OpenSettings());
	TestTrue(TEXT("Settings are open"), Flow.IsSettingsOpen());
	TestFalse(TEXT("Not twice"), Flow.OpenSettings());
	TestFalse(TEXT("Nothing advances behind the settings"), Flow.Advance());
	TestTrue(TEXT("Back closes the settings first"), Flow.Back());
	TestFalse(TEXT("Settings closed"), Flow.IsSettingsOpen());
	TestEqual(TEXT("Still paused"), Flow.Get(), EScreen::Paused);
	TestTrue(TEXT("Back resumes"), Flow.Back());
	TestEqual(TEXT("Playing"), Flow.Get(), EScreen::Playing);

	// Back to the start screen from the pause menu, even with the settings open.
	TestTrue(TEXT("Pause again"), Flow.Pause());
	TestTrue(TEXT("Settings"), Flow.OpenSettings());
	TestTrue(TEXT("To start"), Flow.ToStart());
	TestEqual(TEXT("Start screen"), Flow.Get(), EScreen::Start);
	TestFalse(TEXT("Settings closed on the way"), Flow.IsSettingsOpen());
	TestFalse(TEXT("ToStart only from the pause menu"), Flow.ToStart());

	// The start screen has settings too.
	TestTrue(TEXT("Settings from the start screen"), Flow.OpenSettings());
	TestTrue(TEXT("Close"), Flow.Back());
	TestEqual(TEXT("Back on the start screen"), Flow.Get(), EScreen::Start);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsChoicesTest, "CenizaYLuz.Logic.Screens.SettingsChoices", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsChoicesTest::RunTest(const FString& Parameters)
{
	// Three text sizes, each larger than the one before.
	TestTrue(TEXT("Text sizes grow"), GetTextScale(ETextSize::Normal) < GetTextScale(ETextSize::Large) &&
										  GetTextScale(ETextSize::Large) < GetTextScale(ETextSize::ExtraLarge));
	TestEqual(TEXT("Normal is the base size"), GetTextScale(ETextSize::Normal), 1.0);

	// Every frame-rate choice is a value the settings accept as they are.
	for (const int32 Preset : FpsLimitPresets)
	{
		FSettings Settings;
		Settings.FpsLimit = Preset;
		TestEqual(*FString::Printf(TEXT("Cap %d survives sanitizing"), Preset), SanitizeSettings(Settings).FpsLimit, Preset);
	}
	TArray<int32> Fps = MakeFpsLimitChoices(75);
	TestEqual(TEXT("A custom cap is added in order"), Fps[2], 75);
	TestEqual(TEXT("No cap stays last"), Fps.Last(), 0);
	TestEqual(TEXT("A preset is not repeated"), MakeFpsLimitChoices(60).Num(), static_cast<int32>(UE_ARRAY_COUNT(FpsLimitPresets)));
	TestEqual(TEXT("An invalid cap is not offered"), MakeFpsLimitChoices(10).Num(), static_cast<int32>(UE_ARRAY_COUNT(FpsLimitPresets)));

	// Resolutions: filtered, unique, sorted; the current one is kept.
	const TArray<FIntPoint> Reported = {{1920, 1080}, {1280, 720}, {1920, 1080}, {320, 200}, {2560, 1440}, {99999, 99999}};
	const TArray<FIntPoint> Resolutions = MakeResolutionChoices(Reported, FIntPoint(1600, 900));
	TestEqual(TEXT("Four valid resolutions plus the current one"), Resolutions.Num(), 4);
	TestTrue(TEXT("Smallest first"), Resolutions[0] == FIntPoint(1280, 720));
	TestTrue(TEXT("Current in order"), Resolutions[1] == FIntPoint(1600, 900));
	TestTrue(TEXT("Largest last"), Resolutions.Last() == FIntPoint(2560, 1440));
	TestEqual(TEXT("With nothing reported the current one is the only choice"), MakeResolutionChoices({}, FIntPoint(1920, 1080)).Num(), 1);
	TestEqual(TEXT("Nothing valid at all"), MakeResolutionChoices({}, FIntPoint(1, 1)).Num(), 0);

	// Steps for sliders.
	const TArray<float> Sensitivity = MakeStepValues(SettingsLimits::Sensitivity.Min, SettingsLimits::Sensitivity.Max, SensitivityStep);
	TestEqual(TEXT("0.2 to 3.0 in steps of 0.1"), Sensitivity.Num(), 29);
	TestEqual(TEXT("Ends at the maximum"), Sensitivity.Last(), 3.0f);
	TestEqual(TEXT("The default is one of the values"), Sensitivity[FindNearestIndex(Sensitivity, SettingsLimits::Sensitivity.Default)],
		1.0f, 1e-5f);
	const TArray<float> Fov = MakeStepValues(SettingsLimits::FieldOfView.Min, SettingsLimits::FieldOfView.Max, FieldOfViewStep);
	TestEqual(TEXT("70 to 120 in steps of 5"), Fov.Num(), 11);
	const TArray<float> Volume = MakeStepValues(0.0f, 1.0f, VolumeStep);
	TestEqual(TEXT("Volumes in tenths"), Volume.Num(), 11);
	TestEqual(TEXT("Max is last even if the step does not divide the range"), MakeStepValues(0.0f, 1.0f, 0.3f).Last(), 1.0f);
	TestEqual(TEXT("No step: min and max"), MakeStepValues(0.0f, 1.0f, 0.0f).Num(), 2);
	TestEqual(TEXT("An empty range"), MakeStepValues(2.0f, 1.0f, 0.1f).Num(), 0);
	TestEqual(TEXT("Nearest of nothing"), FindNearestIndex({}, 1.0f), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("Nearest value"), FindNearestIndex(Volume, 0.74f), 7);

	// Moving through a list of choices.
	TestEqual(TEXT("Wraps forward"), StepIndex(3, 4, 1, true), 0);
	TestEqual(TEXT("Wraps back"), StepIndex(0, 4, -1, true), 3);
	TestEqual(TEXT("Stops at the end"), StepIndex(3, 4, 1, false), 3);
	TestEqual(TEXT("Stops at the start"), StepIndex(0, 4, -1, false), 0);
	TestEqual(TEXT("Empty list"), StepIndex(5, 0, 1, true), 0);

	// Which changes need the engine's display settings applied.
	const FSettings Base;
	FSettings Same = Base;
	Same.bReduceMotion = true;
	Same.TextSize = ETextSize::Large;
	Same.MasterVolume = 0.2f;
	TestFalse(TEXT("Accessibility and audio do not touch the display"), NeedsDisplayApply(Base, Same));
	FSettings Changed = Base;
	Changed.bVSync = !Base.bVSync;
	TestTrue(TEXT("V-Sync does"), NeedsDisplayApply(Base, Changed));
	Changed = Base;
	Changed.Quality = 0;
	TestTrue(TEXT("Quality does"), NeedsDisplayApply(Base, Changed));
	Changed = Base;
	Changed.ResolutionWidth = 1280;
	TestTrue(TEXT("Resolution does"), NeedsDisplayApply(Base, Changed));
	Changed = Base;
	Changed.FpsLimit = 0;
	TestTrue(TEXT("The cap does"), NeedsDisplayApply(Base, Changed));
	Changed = Base;
	Changed.WindowMode = EWindowMode::Windowed;
	TestTrue(TEXT("The window mode does"), NeedsDisplayApply(Base, Changed));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenFlowDeathTest, "CenizaYLuz.Logic.ScreenFlow.DeathAndRetry", CENIZA_LOGIC_TEST_FLAGS)
bool FScreenFlowDeathTest::RunTest(const FString& Parameters)
{
	FScreenFlow Flow;
	Flow.Begin(true);
	TestTrue(TEXT("In the game"), Flow.IsPlaying());

	TestTrue(TEXT("A defeat shows the death screen"), Flow.Die());
	TestEqual(TEXT("It is the death screen"), Flow.Get(), EScreen::Dead);
	TestTrue(TEXT("It covers the game"), Flow.IsMenuUp());
	TestFalse(TEXT("It cannot be defeated twice"), Flow.Die());
	TestFalse(TEXT("The game cannot be paused over it"), Flow.Pause());
	TestFalse(TEXT("Back does not leave it: the player must choose"), Flow.Back());
	TestFalse(TEXT("Settings do not open over it"), Flow.OpenSettings());
	TestFalse(TEXT("Advance does nothing there"), Flow.Advance());

	TestTrue(TEXT("Retry goes back to the game"), Flow.Retry());
	TestTrue(TEXT("Playing again"), Flow.IsPlaying());
	TestFalse(TEXT("A retry out of nowhere changes nothing"), Flow.Retry());

	// The other way out: back to the start screen.
	TestTrue(TEXT("Defeated again"), Flow.Die());
	TestTrue(TEXT("Back to the start screen"), Flow.ToStart());
	TestEqual(TEXT("At the start screen"), Flow.Get(), EScreen::Start);
	TestFalse(TEXT("Playing cannot be defeated before it is playing"), Flow.Die());

	// Coming back from the arena the notice was read: the start screen comes first.
	FScreenFlow Back;
	Back.BeginAtStart();
	TestEqual(TEXT("Starts at the start screen"), Back.Get(), EScreen::Start);
	TestTrue(TEXT("From there the choice of character"), Back.Advance());
	TestEqual(TEXT("Select"), Back.Get(), EScreen::Select);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenFlowPanelTest, "CenizaYLuz.Logic.Screens.PanelPausesAndComesBack", CENIZA_LOGIC_TEST_FLAGS)
bool FScreenFlowPanelTest::RunTest(const FString& Parameters)
{
	FScreenFlow Flow;
	Flow.Begin(true);
	TestTrue(TEXT("A panel opens over the game"), Flow.OpenPanel());
	TestTrue(TEXT("It is a menu"), Flow.IsMenuUp());
	TestFalse(TEXT("Not twice"), Flow.OpenPanel());
	TestFalse(TEXT("Nobody falls in a panel"), Flow.Die());
	TestTrue(TEXT("Pause from a panel"), Flow.Pause());
	TestTrue(TEXT("Settings"), Flow.OpenSettings());
	TestTrue(TEXT("Back closes the settings"), Flow.Back());
	TestTrue(TEXT("Back resumes"), Flow.Back());
	TestEqual(TEXT("To the panel again"), Flow.Get(), EScreen::Panel);
	TestTrue(TEXT("Back closes the panel"), Flow.Back());
	TestEqual(TEXT("Playing"), Flow.Get(), EScreen::Playing);
	TestFalse(TEXT("Nothing to close"), Flow.ClosePanel());

	TestTrue(TEXT("Open"), Flow.OpenPanel());
	TestTrue(TEXT("Pause"), Flow.Pause());
	TestTrue(TEXT("To start"), Flow.ToStart());
	Flow.Begin(true);
	TestTrue(TEXT("Pause while playing"), Flow.Pause());
	TestTrue(TEXT("Back"), Flow.Back());
	TestEqual(TEXT("The old panel is forgotten"), Flow.Get(), EScreen::Playing);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FScreenFlowPanelFromPauseTest, "CenizaYLuz.Logic.Screens.InventoryFromThePauseGoesBackToIt", CENIZA_LOGIC_TEST_FLAGS)
bool FScreenFlowPanelFromPauseTest::RunTest(const FString& Parameters)
{
	FScreenFlow Flow;
	Flow.Begin(true);
	TestFalse(TEXT("Only from the pause"), Flow.OpenPanelFromPause());
	TestTrue(TEXT("Pause"), Flow.Pause());
	TestTrue(TEXT("Settings"), Flow.OpenSettings());
	TestFalse(TEXT("Not under the settings"), Flow.OpenPanelFromPause());
	TestTrue(TEXT("Back to the pause"), Flow.Back());
	TestTrue(TEXT("The inventory opens"), Flow.OpenPanelFromPause());
	TestTrue(TEXT("It knows where it came from"), Flow.IsPanelFromPause());
	TestFalse(TEXT("It is already part of the pause"), Flow.Pause());
	TestTrue(TEXT("It closes"), Flow.ClosePanel());
	TestEqual(TEXT("To the pause"), Flow.Get(), EScreen::Paused);
	TestTrue(TEXT("Back works the same"), Flow.OpenPanelFromPause() && Flow.Back());
	TestEqual(TEXT("To the pause again"), Flow.Get(), EScreen::Paused);
	TestTrue(TEXT("Back resumes"), Flow.Back());
	TestEqual(TEXT("Playing"), Flow.Get(), EScreen::Playing);

	TestTrue(TEXT("A panel of the game"), Flow.OpenPanel());
	TestFalse(TEXT("Is not one of the pause"), Flow.IsPanelFromPause());
	TestTrue(TEXT("Pause over it"), Flow.Pause());
	TestFalse(TEXT("No second panel over a paused one"), Flow.OpenPanelFromPause());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
