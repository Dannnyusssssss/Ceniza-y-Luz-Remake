#include "CenizaSettings.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	/** A version 2 file as the build before the damage setting wrote it: every v2 setting, the bindings of two actions (test data only). */
	const TCHAR* const V2Text = TEXT("version=2\nquality=1\nresolution_width=1280\nresolution_height=720\nwindow_mode=2\nvsync=1\n")
		TEXT("fps_limit=60\nmuted=0\nvolume_master=0.6\nvolume_music=0.3\nvolume_effects=0.9\nsensitivity=1.2\n")
			TEXT("invert_x=0\ninvert_y=1\nreduce_flashing=1\nreduce_motion=0\ntext_size=1\ncolorblind_mode=2\nfov=90\n")
				TEXT("bind_dodge=F;;Gamepad_FaceButton_Bottom;\nbind_lock_on=T;;Gamepad_LeftTrigger;\n");
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsDamageMigrationTest, "CenizaYLuz.Logic.Settings.MigrationFromV2", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsDamageMigrationTest::RunTest(const FString& Parameters)
{
	const FSettingsParseResult Result = ParseSettings(FString(V2Text));
	TestFalse(TEXT("Not corrupt"), Result.bWasCorrupt);
	TestTrue(TEXT("Flagged as migrated"), Result.bMigrated);
	TestEqual(TEXT("Source version"), Result.SourceVersion, 2);
	TestEqual(TEXT("Result is the current version"), Result.Settings.Version, SettingsVersion);
	TestEqual(TEXT("An old save takes normal damage"), Result.Settings.DamageTaken, EDamageTaken::Normal);
	TestEqual(TEXT("The new setting is not reported as missing"), Result.MissingEntryCount, GameActionCount - 2 + 0);
	TestEqual(TEXT("No invalid entries"), Result.InvalidEntryCount, 0);
	TestEqual(TEXT("No unknown entries"), Result.UnknownEntryCount, 0);

	// What the player had is kept.
	TestEqual(TEXT("Quality kept"), Result.Settings.Quality, 1);
	TestTrue(TEXT("Reduce flashing kept"), Result.Settings.bReduceFlashing);
	TestEqual(TEXT("Text size kept"), Result.Settings.TextSize, ETextSize::Large);
	TestEqual(TEXT("Dodge key kept"), Result.Settings.Bindings.Get(EGameAction::Dodge).Slots[0], FString(TEXT("F")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSettingsDamageRoundTripTest, "CenizaYLuz.Logic.Settings.DamageTakenSavedAndChecked", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsDamageRoundTripTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Normal by default"), FSettings().DamageTaken, EDamageTaken::Normal);
	TestTrue(TEXT("The default is in range"), SettingsLimits::DamageTaken.Contains(SettingsLimits::DamageTaken.Default));

	FSettings Reduced;
	Reduced.DamageTaken = EDamageTaken::Reduced;
	const FString Text = SerializeSettings(Reduced);
	TestTrue(TEXT("Written with its own line"), Text.Contains(TEXT("damage_taken=1\n")));
	const FSettingsParseResult Back = ParseSettings(Text);
	TestEqual(TEXT("Read back as reduced"), Back.Settings.DamageTaken, EDamageTaken::Reduced);
	TestFalse(TEXT("Not migrated"), Back.bMigrated);
	TestTrue(TEXT("The whole file round-trips"), Back.Settings == Reduced);

	// A value out of range falls back to normal and is counted; sanitizing forces it into range as well.
	const FSettingsParseResult Bad = ParseSettings(FString::Printf(TEXT("version=%d\ndamage_taken=7\n"), SettingsVersion));
	TestEqual(TEXT("Out of range: normal"), Bad.Settings.DamageTaken, EDamageTaken::Normal);
	TestEqual(TEXT("Counted as invalid"), Bad.InvalidEntryCount, 1);
	FSettings Wild;
	Wild.DamageTaken = static_cast<EDamageTaken>(9);
	TestEqual(TEXT("Sanitized to the highest allowed"), SanitizeSettings(Wild).DamageTaken, EDamageTaken::Reduced);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
