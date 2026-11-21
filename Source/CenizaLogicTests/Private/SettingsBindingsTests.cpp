#include "CenizaSettings.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	/** A version 1 file as the first release wrote it: every v1 setting, no bindings (test data only). */
	const TCHAR* const V1Text = TEXT("version=1\nquality=3\nresolution_width=2560\nresolution_height=1440\nwindow_mode=2\nvsync=0\n")
		TEXT("fps_limit=144\nmuted=1\nvolume_master=0.5\nvolume_music=0.25\nvolume_effects=0.8\nsensitivity=1.7\n")
			TEXT("invert_x=1\ninvert_y=1\nreduce_flashing=1\nreduce_motion=1\ntext_size=2\ncolorblind_mode=3\nfov=85\n");
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsMigrationV1Test, "CenizaYLuz.Logic.Settings.MigrationFromV1", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsMigrationV1Test::RunTest(const FString& Parameters)
{
	const FSettingsParseResult Result = ParseSettings(FString(V1Text));
	TestFalse(TEXT("Not corrupt"), Result.bWasCorrupt);
	TestTrue(TEXT("Flagged as migrated"), Result.bMigrated);
	TestEqual(TEXT("Source version"), Result.SourceVersion, 1);
	TestEqual(TEXT("Result is the current version"), Result.Settings.Version, SettingsVersion);
	TestEqual(TEXT("No invalid entries"), Result.InvalidEntryCount, 0);
	TestEqual(TEXT("No missing entries (the bindings are filled in by the migration)"), Result.MissingEntryCount, 0);
	TestEqual(TEXT("No unknown entries"), Result.UnknownEntryCount, 0);

	// Everything the player had is kept.
	TestEqual(TEXT("Quality kept"), Result.Settings.Quality, 3);
	TestEqual(TEXT("Resolution kept"), Result.Settings.ResolutionWidth, 2560);
	TestEqual(TEXT("Window mode kept"), Result.Settings.WindowMode, EWindowMode::Windowed);
	TestEqual(TEXT("FPS cap kept"), Result.Settings.FpsLimit, 144);
	TestTrue(TEXT("Muted kept"), Result.Settings.bMuted);
	TestEqual(TEXT("Sensitivity kept"), Result.Settings.Sensitivity, 1.7f);
	TestTrue(TEXT("Invert Y kept"), Result.Settings.bInvertY);
	TestTrue(TEXT("Reduce flashing kept"), Result.Settings.bReduceFlashing);
	TestTrue(TEXT("Reduce motion kept"), Result.Settings.bReduceMotion);
	TestEqual(TEXT("Text size kept"), Result.Settings.TextSize, ETextSize::ExtraLarge);
	TestEqual(TEXT("Field of view kept"), Result.Settings.FieldOfView, 85.0f);

	// The new part is the standard set of bindings.
	TestTrue(TEXT("Bindings are the defaults"), Result.Settings.Bindings == MakeDefaultBindings());

	// What is written next time is the current version, and reads back identical without migrating.
	const FString Text = SerializeSettings(Result.Settings);
	TestTrue(TEXT("Written as the current version"), Text.StartsWith(FString::Printf(TEXT("version=%d\n"), SettingsVersion)));
	const FSettingsParseResult Again = ParseSettings(Text);
	TestFalse(TEXT("Rewritten file is current"), Again.bMigrated);
	TestTrue(TEXT("Rewritten file reads back identical"), Again.Settings == Result.Settings);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsMigrationChainTest, "CenizaYLuz.Logic.Settings.MigrationFromV0ThroughV1", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsMigrationChainTest::RunTest(const FString& Parameters)
{
	// A version 0 file goes through both steps in one read.
	const FSettingsParseResult Result = ParseSettings(TEXT("version=0\nvolume=40\nfullscreen=1\nquality=1\ninvert=1\n"));
	TestFalse(TEXT("Not corrupt"), Result.bWasCorrupt);
	TestTrue(TEXT("Migrated"), Result.bMigrated);
	TestEqual(TEXT("Source version"), Result.SourceVersion, 0);
	TestEqual(TEXT("Current version"), Result.Settings.Version, SettingsVersion);
	TestEqual(TEXT("Volume from the first step"), Result.Settings.MasterVolume, 0.4f);
	TestTrue(TEXT("Bindings from the second step"), Result.Settings.Bindings == MakeDefaultBindings());
	TestEqual(TEXT("No unknown keys"), Result.UnknownEntryCount, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsBindingsRoundTripTest, "CenizaYLuz.Logic.Settings.BindingsRoundTrip", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsBindingsRoundTripTest::RunTest(const FString& Parameters)
{
	FSettings Custom;
	SetBinding(Custom.Bindings, EGameAction::Dodge, 0, TEXT("F"));
	SetBinding(Custom.Bindings, EGameAction::Dodge, 2, TEXT("Gamepad_FaceButton_Right"));
	TestEqual(TEXT("Free the Up key"), SetBinding(Custom.Bindings, EGameAction::CameraUp, 0, TEXT("")), EBindResult::Ok);
	TestEqual(TEXT("Forward on Up"), SetBinding(Custom.Bindings, EGameAction::MoveForward, 0, TEXT("Up")), EBindResult::Ok);
	TestEqual(TEXT("Second pulse key"), SetBinding(Custom.Bindings, EGameAction::Pulse, 1, TEXT("Z")), EBindResult::Ok);
	TestTrue(TEXT("The fixture is valid"), AreBindingsValid(Custom.Bindings));

	const FString Text = SerializeSettings(Custom);
	TestTrue(TEXT("The file has a line per action"), Text.Contains(TEXT("bind_dodge=F;;Gamepad_FaceButton_Right;\n")));
	const FSettingsParseResult Result = ParseSettings(Text);
	TestFalse(TEXT("Not migrated"), Result.bMigrated);
	TestEqual(TEXT("Nothing invalid"), Result.InvalidEntryCount, 0);
	TestEqual(TEXT("Nothing missing"), Result.MissingEntryCount, 0);
	TestEqual(TEXT("Nothing unknown"), Result.UnknownEntryCount, 0);
	TestTrue(TEXT("Bindings survive the round trip"), Result.Settings.Bindings == Custom.Bindings);
	TestTrue(TEXT("The whole settings survive"), Result.Settings == Custom);

	// The file stays small: well inside the length limit, also in the worst case of long key names.
	TestTrue(TEXT("Fits the length limit"), Text.Len() < SettingsMaxRawLength / 2);
	TArray<FString> Lines;
	Text.ParseIntoArrayLines(Lines);
	TestEqual(TEXT("Lines: version, 19 settings and one per action"), Lines.Num(), 1 + 19 + GameActionCount);

	// A file with only the version has every binding missing (and counted), and the defaults in their place.
	const FSettingsParseResult OnlyVersion = ParseSettings(FString::Printf(TEXT("version=%d\n"), SettingsVersion));
	TestFalse(TEXT("Not corrupt"), OnlyVersion.bWasCorrupt);
	TestEqual(TEXT("Missing: 19 settings and one line per action"), OnlyVersion.MissingEntryCount, 19 + GameActionCount);
	TestTrue(TEXT("All defaults"), OnlyVersion.Settings == FSettings());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsBindingsBadLinesTest, "CenizaYLuz.Logic.Settings.BindingsBadLines", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsBindingsBadLinesTest::RunTest(const FString& Parameters)
{
	const FInputBindings Defaults = MakeDefaultBindings();
	struct FCase
	{
		const TCHAR* Line;
		EGameAction Action;
		const TCHAR* Why;
	};
	const FCase Cases[] = {
		{TEXT("bind_dodge=Banana;;Gamepad_FaceButton_Bottom;"), EGameAction::Dodge, TEXT("unknown key")},
		{TEXT("bind_dodge=SpaceBar"), EGameAction::Dodge, TEXT("one slot only")},
		{TEXT("bind_dodge=;;;"), EGameAction::Dodge, TEXT("required action empty")},
		{TEXT("bind_dodge=SpaceBar;;SpaceBar;"), EGameAction::Dodge, TEXT("keyboard key in the gamepad slot")},
		{TEXT("bind_dodge=Escape;;Gamepad_FaceButton_Bottom;"), EGameAction::Dodge, TEXT("Escape on another action")},
		{TEXT("bind_move_forward=W;;Gamepad_FaceButton_Top;"), EGameAction::MoveForward, TEXT("button on an action that uses the stick")},
		{TEXT("bind_pause=Escape;Escape;Gamepad_Special_Right;"), EGameAction::Pause, TEXT("same key twice")},
		{TEXT("bind_dodge=SpaceBar;;Gamepad_FaceButton_Bottom;;;;"), EGameAction::Dodge, TEXT("too many slots")},
	};
	for (const FCase& Case : Cases)
	{
		const FSettingsParseResult Result = ParseSettings(FString::Printf(TEXT("version=%d\nquality=1\n%s\n"), SettingsVersion, Case.Line));
		const FString Name = FString::Printf(TEXT("%s (%s)"), Case.Line, Case.Why);
		TestFalse(*(Name + TEXT(": not corrupt")), Result.bWasCorrupt);
		TestEqual(*(Name + TEXT(": one invalid entry")), Result.InvalidEntryCount, 1);
		TestTrue(
			*(Name + TEXT(": that action is back to its default")), Result.Settings.Bindings.Get(Case.Action) == Defaults.Get(Case.Action));
		TestEqual(*(Name + TEXT(": the other settings are read")), Result.Settings.Quality, 1);
		TestTrue(*(Name + TEXT(": the bindings are valid")), AreBindingsValid(Result.Settings.Bindings));
	}

	// One bad action does not spoil the good ones.
	const FSettingsParseResult Mixed =
		ParseSettings(FString::Printf(TEXT("version=%d\nbind_pulse=G;;Gamepad_RightShoulder;\nbind_dodge=Banana;;;\n"), SettingsVersion));
	TestEqual(TEXT("Good line kept"), Mixed.Settings.Bindings.Get(EGameAction::Pulse).Slots[0], FString(TEXT("G")));
	TestEqual(TEXT("One invalid"), Mixed.InvalidEntryCount, 1);

	// Each line is fine alone but two actions share a key: back to the standard set, counted once.
	const FSettingsParseResult Shared = ParseSettings(FString::Printf(
		TEXT("version=%d\nbind_pulse=E;;Gamepad_RightShoulder;\nbind_interact=E;;Gamepad_FaceButton_Top;\n"), SettingsVersion));
	TestTrue(TEXT("Shared key: standard set"), Shared.Settings.Bindings == Defaults);
	TestEqual(TEXT("Counted once"), Shared.InvalidEntryCount, 1);

	// An unknown action id is an unknown key, not a binding.
	const FSettingsParseResult Unknown = ParseSettings(FString::Printf(TEXT("version=%d\nbind_fly=Q;;;\n"), SettingsVersion));
	TestEqual(TEXT("Unknown action is unknown"), Unknown.UnknownEntryCount, 1);
	TestTrue(TEXT("Defaults"), Unknown.Settings.Bindings == Defaults);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsBindingsSanitizeTest, "CenizaYLuz.Logic.Settings.SanitizeFixesBindings", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsBindingsSanitizeTest::RunTest(const FString& Parameters)
{
	FSettings Wild;
	Wild.Bindings.GetMutable(EGameAction::Dodge).Slots[0] = TEXT("Banana");
	Wild.Bindings.GetMutable(EGameAction::Attack) = FActionBinding();
	TestFalse(TEXT("Wild bindings are invalid"), AreBindingsValid(Wild.Bindings));

	const FSettings Clean = SanitizeSettings(Wild);
	TestTrue(TEXT("Sanitized settings have valid bindings"), AreBindingsValid(Clean.Bindings));

	// What is written is always readable, even from rubbish.
	const FSettingsParseResult Round = ParseSettings(SerializeSettings(Wild));
	TestEqual(TEXT("Nothing invalid was written"), Round.InvalidEntryCount, 0);
	TestTrue(TEXT("It reads back as the sanitized value"), Round.Settings == Clean);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
