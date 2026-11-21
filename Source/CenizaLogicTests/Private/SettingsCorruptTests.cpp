#include "CenizaSettings.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsCorruptTextTest, "CenizaYLuz.Logic.Settings.CorruptText", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsCorruptTextTest::RunTest(const FString& Parameters)
{
	const FSettings Defaults;
	struct FCase
	{
		FString Text;
		const TCHAR* Why;
	};
	const FCase Cases[] = {
		{TEXT("quality=1\nfov=90\n"), TEXT("no version")},
		{TEXT("version=abc\nquality=1\n"), TEXT("version is not a number")},
		{TEXT("version=\nquality=1\n"), TEXT("version is empty")},
		{TEXT("version=-1\nquality=1\n"), TEXT("negative version")},
		{FString::Printf(TEXT("version=%d\nquality=1\n"), SettingsVersion + 1), TEXT("version from a newer game")},
		{TEXT("version=99999999999\n"), TEXT("version overflow")},
		{TEXT("this is not a settings file at all"), TEXT("plain prose")},
		{TEXT("{\"quality\": 1}"), TEXT("another format")},
		{FString::Printf(TEXT("version=1\n%c%c%c\n"), 1, 2, 3), TEXT("control characters")},
		{FString::Printf(TEXT("version=1\nquality=1%c\n"), 0x7F), TEXT("delete character")},
		{FString::ChrN(SettingsMaxRawLength + 1, TEXT('a')), TEXT("too long")},
		{TEXT("version=1\n") + FString::ChrN(SettingsMaxRawLength, TEXT('\n')), TEXT("too long with a valid start")},
	};

	for (const FCase& Case : Cases)
	{
		const FSettingsParseResult Result = ParseSettings(Case.Text);
		TestTrue(*FString::Printf(TEXT("%s: flagged as corrupt"), Case.Why), Result.bWasCorrupt);
		TestTrue(*FString::Printf(TEXT("%s: defaults"), Case.Why), Result.Settings == Defaults);
		TestEqual(*FString::Printf(TEXT("%s: no source version"), Case.Why), Result.SourceVersion, -1);
		TestFalse(*FString::Printf(TEXT("%s: not migrated"), Case.Why), Result.bMigrated);
	}

	// The limit is on length: exactly at the limit is still readable.
	const FString Padding = FString::ChrN(SettingsMaxRawLength - 10, TEXT('\n'));
	TestFalse(TEXT("Exactly at the length limit is accepted"), ParseSettings(TEXT("version=1\n") + Padding).bWasCorrupt);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsEmptyTextTest, "CenizaYLuz.Logic.Settings.EmptyText", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsEmptyTextTest::RunTest(const FString& Parameters)
{
	const FString Texts[] = {FString(), TEXT(" "), TEXT("\n\n"), TEXT(" \r\n\t \r\n")};
	for (const FString& Text : Texts)
	{
		const FSettingsParseResult Result = ParseSettings(Text);
		TestTrue(TEXT("Empty or blank text is flagged as corrupt"), Result.bWasCorrupt);
		TestTrue(TEXT("Empty or blank text gives defaults"), Result.Settings == FSettings());
	}

	// Comments only: there is no version, so it cannot be trusted either.
	TestTrue(TEXT("Comments only"), ParseSettings(TEXT("# nothing here\n")).bWasCorrupt);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsMigrationV0Test, "CenizaYLuz.Logic.Settings.MigrationFromV0", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsMigrationV0Test::RunTest(const FString& Parameters)
{
	// Fixture: a minimal version 0 file (test data only). It had one volume in percent, a fullscreen flag,
	// a quality of 0-2 and a vertical inversion flag.
	const FString V0 = TEXT("version=0\nvolume=40\nfullscreen=1\nquality=1\ninvert=1\n");

	const FSettingsParseResult Result = ParseSettings(V0);
	TestFalse(TEXT("Not corrupt"), Result.bWasCorrupt);
	TestTrue(TEXT("Flagged as migrated"), Result.bMigrated);
	TestEqual(TEXT("Source version"), Result.SourceVersion, 0);
	TestEqual(TEXT("Result is the current version"), Result.Settings.Version, SettingsVersion);
	TestEqual(TEXT("Volume percent becomes master volume"), Result.Settings.MasterVolume, 0.4f);
	TestEqual(TEXT("Fullscreen flag becomes window mode"), Result.Settings.WindowMode, EWindowMode::Fullscreen);
	TestEqual(TEXT("Quality keeps its value"), Result.Settings.Quality, 1);
	TestTrue(TEXT("Inversion becomes invert Y"), Result.Settings.bInvertY);
	TestFalse(TEXT("Invert X did not exist and stays off"), Result.Settings.bInvertX);
	TestEqual(TEXT("Old keys are not reported as unknown"), Result.UnknownEntryCount, 0);
	TestEqual(TEXT("Nothing invalid"), Result.InvalidEntryCount, 0);
	TestEqual(TEXT("New settings have their default"), Result.Settings.FieldOfView, SettingsLimits::FieldOfView.Default);
	TestFalse(TEXT("Reduce flashing keeps its default"), Result.Settings.bReduceFlashing);

	// Windowed and the other values.
	const FSettingsParseResult Windowed = ParseSettings(TEXT("version=0\nvolume=100\nfullscreen=0\ninvert=0\n"));
	TestEqual(TEXT("Not fullscreen becomes windowed"), Windowed.Settings.WindowMode, EWindowMode::Windowed);
	TestEqual(TEXT("Volume 100 is 1"), Windowed.Settings.MasterVolume, 1.0f);
	TestFalse(TEXT("Invert off"), Windowed.Settings.bInvertY);

	// Migrated settings written as the new version read back as the same thing and are no longer migrated.
	const FSettingsParseResult Again = ParseSettings(SerializeSettings(Result.Settings));
	TestFalse(TEXT("Rewritten file is current"), Again.bMigrated);
	TestTrue(TEXT("Rewritten file reads back identical"), Again.Settings == Result.Settings);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSettingsMigrationV0BadValuesTest, "CenizaYLuz.Logic.Settings.MigrationFromV0BadValues", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsMigrationV0BadValuesTest::RunTest(const FString& Parameters)
{
	const FSettings Defaults;
	const FSettingsParseResult Result = ParseSettings(TEXT("version=0\nvolume=250\nfullscreen=perhaps\nquality=9\ninvert=1\n"));
	TestFalse(TEXT("Not corrupt"), Result.bWasCorrupt);
	TestTrue(TEXT("Migrated"), Result.bMigrated);
	TestEqual(TEXT("Volume over 100 percent is dropped"), Result.Settings.MasterVolume, Defaults.MasterVolume);
	TestEqual(TEXT("Bad fullscreen is dropped"), Result.Settings.WindowMode, Defaults.WindowMode);
	TestEqual(TEXT("Quality out of range is dropped"), Result.Settings.Quality, Defaults.Quality);
	TestTrue(TEXT("The good value is kept"), Result.Settings.bInvertY);
	TestEqual(TEXT("Three invalid entries"), Result.InvalidEntryCount, 3);

	// A v0 file that already carries a new-style key keeps the new one.
	const FSettingsParseResult Both = ParseSettings(TEXT("version=0\nvolume=10\nvolume_master=0.9\n"));
	TestEqual(TEXT("The new key wins over the old one"), Both.Settings.MasterVolume, 0.9f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
