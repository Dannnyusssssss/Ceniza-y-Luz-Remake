#include "CenizaSettings.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	/** Settings with every field away from its default and inside its range. */
	FSettings MakeCustomSettings()
	{
		FSettings S;
		S.Quality = 3;
		S.ResolutionWidth = 2560;
		S.ResolutionHeight = 1440;
		S.WindowMode = EWindowMode::Windowed;
		S.bVSync = false;
		S.FpsLimit = 144;
		S.bMuted = true;
		S.MasterVolume = 0.5f;
		S.MusicVolume = 0.25f;
		S.EffectsVolume = 0.8f;
		S.Sensitivity = 1.7f;
		S.bInvertX = true;
		S.bInvertY = true;
		S.bReduceFlashing = true;
		S.bReduceMotion = true;
		S.TextSize = ETextSize::ExtraLarge;
		S.Colorblind = EColorblindMode::Tritanopia;
		S.FieldOfView = 85.0f;
		S.DamageTaken = EDamageTaken::Reduced;
		S.bHudAlwaysVisible = true;
		S.DialogueSpeed = EDialogueSpeed::Instant;
		S.bNoticeSeen = true;
		SetBinding(S.Bindings, EGameAction::Dodge, 0, TEXT("F"));
		SetBinding(S.Bindings, EGameAction::Mute, 0, TEXT(""));
		return S;
	}

	bool InRange(const FSettings& S)
	{
		return SanitizeSettings(S) == S;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsDefaultsTest, "CenizaYLuz.Logic.Settings.Defaults", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsDefaultsTest::RunTest(const FString& Parameters)
{
	const FSettings Defaults;
	TestEqual(TEXT("Version"), Defaults.Version, SettingsVersion);
	TestTrue(TEXT("Defaults are inside their ranges"), InRange(Defaults));
	TestFalse(TEXT("Reduce flashing starts off"), Defaults.bReduceFlashing);
	TestFalse(TEXT("Reduce motion starts off"), Defaults.bReduceMotion);
	TestTrue(
		TEXT("The cap default is a usable cap or zero"), Defaults.FpsLimit == 0 || Defaults.FpsLimit >= SettingsLimits::FpsLimitMinActive);
	TestTrue(TEXT("Text sizes: at least three"), SettingsLimits::TextSize.Max - SettingsLimits::TextSize.Min + 1 >= 3);

	// Every range must contain its own default and be ordered.
	TestTrue(TEXT("Quality range"), SettingsLimits::Quality.Contains(SettingsLimits::Quality.Default));
	TestTrue(TEXT("Sensitivity range"), SettingsLimits::Sensitivity.Contains(SettingsLimits::Sensitivity.Default));
	TestTrue(TEXT("FOV range"), SettingsLimits::FieldOfView.Contains(SettingsLimits::FieldOfView.Default));
	TestTrue(TEXT("Music range"), SettingsLimits::MusicVolume.Contains(SettingsLimits::MusicVolume.Default));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsRoundTripTest, "CenizaYLuz.Logic.Settings.RoundTrip", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsRoundTripTest::RunTest(const FString& Parameters)
{
	const FSettings Custom = MakeCustomSettings();
	TestTrue(TEXT("The fixture is valid"), InRange(Custom));

	const FSettingsParseResult Result = ParseSettings(SerializeSettings(Custom));
	TestFalse(TEXT("Not corrupt"), Result.bWasCorrupt);
	TestFalse(TEXT("Not migrated"), Result.bMigrated);
	TestEqual(TEXT("Version found"), Result.SourceVersion, SettingsVersion);
	TestEqual(TEXT("No invalid entries"), Result.InvalidEntryCount, 0);
	TestEqual(TEXT("No missing entries"), Result.MissingEntryCount, 0);
	TestEqual(TEXT("No unknown entries"), Result.UnknownEntryCount, 0);
	TestTrue(TEXT("Custom settings survive a round trip unchanged"), Result.Settings == Custom);

	const FSettingsParseResult DefaultResult = ParseSettings(SerializeSettings(FSettings()));
	TestTrue(TEXT("Defaults survive a round trip unchanged"), DefaultResult.Settings == FSettings());
	TestEqual(TEXT("Defaults: nothing missing"), DefaultResult.MissingEntryCount, 0);

	// Serialization is stable: writing what was read gives the same text.
	const FString Text = SerializeSettings(Custom);
	TestEqual(TEXT("Stable text"), SerializeSettings(Result.Settings), Text);
	TestTrue(TEXT("Version is the first line"), Text.StartsWith(FString::Printf(TEXT("version=%d\n"), SettingsVersion)));
	TestEqual(TEXT("The current version is 4"), SettingsVersion, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsOutOfRangeTest, "CenizaYLuz.Logic.Settings.OutOfRangeAndWrongType", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsOutOfRangeTest::RunTest(const FString& Parameters)
{
	const FSettings Defaults;
	// Each bad line is checked alone on top of a valid file: only that setting returns to its default.
	struct FCase
	{
		const TCHAR* Line;
		const TCHAR* Why;
	};
	const FCase Cases[] = {
		{TEXT("quality=9"), TEXT("int above range")},
		{TEXT("quality=-1"), TEXT("int below range")},
		{TEXT("quality=high"), TEXT("int not a number")},
		{TEXT("quality=2.5"), TEXT("int with decimals")},
		{TEXT("quality=99999999999999"), TEXT("int overflow")},
		{TEXT("quality="), TEXT("empty value")},
		{TEXT("resolution_width=100"), TEXT("resolution too small")},
		{TEXT("window_mode=3"), TEXT("enum above range")},
		{TEXT("fps_limit=15"), TEXT("cap between 1 and 29")},
		{TEXT("fps_limit=361"), TEXT("cap above range")},
		{TEXT("vsync=maybe"), TEXT("bool not a bool")},
		{TEXT("vsync=2"), TEXT("bool number")},
		{TEXT("volume_master=1.5"), TEXT("float above range")},
		{TEXT("volume_music=-0.1"), TEXT("float below range")},
		{TEXT("volume_effects=loud"), TEXT("float not a number")},
		{TEXT("sensitivity=1e3"), TEXT("float with exponent")},
		{TEXT("sensitivity=nan"), TEXT("float NaN")},
		{TEXT("sensitivity=inf"), TEXT("float infinity")},
		{TEXT("sensitivity=1.2.3"), TEXT("float with two dots")},
		{TEXT("fov=500"), TEXT("fov above range")},
		{TEXT("text_size=7"), TEXT("text size above range")},
		{TEXT("colorblind_mode=-2"), TEXT("colorblind below range")},
		{TEXT("reduce_flashing=yes"), TEXT("accessibility bool not a bool")},
	};

	for (const FCase& Case : Cases)
	{
		// The bad line goes first so that it wins over the valid one only if the parser trusts it.
		const FString Text = FString::Printf(TEXT("version=%d\n%s\n"), SettingsVersion, Case.Line);
		const FSettingsParseResult Result = ParseSettings(Text);
		const FString Name = FString::Printf(TEXT("%s (%s)"), Case.Line, Case.Why);
		TestFalse(*(Name + TEXT(": not corrupt")), Result.bWasCorrupt);
		TestEqual(*(Name + TEXT(": one invalid entry")), Result.InvalidEntryCount, 1);
		TestTrue(*(Name + TEXT(": everything is its default")), Result.Settings == Defaults);
	}

	// A bad value does not spoil the good ones around it.
	const FSettingsParseResult Mixed = ParseSettings(TEXT("version=1\nquality=1\nfov=999\ninvert_y=1\nvolume_master=0.25\nfps_limit=7\n"));
	TestEqual(TEXT("Good int kept"), Mixed.Settings.Quality, 1);
	TestTrue(TEXT("Good bool kept"), Mixed.Settings.bInvertY);
	TestEqual(TEXT("Good float kept"), Mixed.Settings.MasterVolume, 0.25f);
	TestEqual(TEXT("Bad fov replaced"), Mixed.Settings.FieldOfView, SettingsLimits::FieldOfView.Default);
	TestEqual(TEXT("Bad cap replaced"), Mixed.Settings.FpsLimit, SettingsLimits::FpsLimit.Default);
	TestEqual(TEXT("Two invalid entries"), Mixed.InvalidEntryCount, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsEdgeValuesTest, "CenizaYLuz.Logic.Settings.AcceptedEdgeValues", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsEdgeValuesTest::RunTest(const FString& Parameters)
{
	const FSettingsParseResult Result = ParseSettings(
		TEXT("version=1\nquality=0\nfps_limit=0\nvolume_master=0\nvolume_music=1\nsensitivity=3\nfov=70\nvsync=true\ninvert_x=FALSE\n"));
	TestEqual(TEXT("Lowest quality"), Result.Settings.Quality, 0);
	TestEqual(TEXT("Zero means no cap"), Result.Settings.FpsLimit, 0);
	TestEqual(TEXT("Volume at 0"), Result.Settings.MasterVolume, 0.0f);
	TestEqual(TEXT("Volume at 1"), Result.Settings.MusicVolume, 1.0f);
	TestEqual(TEXT("Sensitivity at the maximum"), Result.Settings.Sensitivity, 3.0f);
	TestEqual(TEXT("FOV at the minimum"), Result.Settings.FieldOfView, 70.0f);
	TestTrue(TEXT("Bool as true"), Result.Settings.bVSync);
	TestFalse(TEXT("Bool as FALSE"), Result.Settings.bInvertX);
	TestEqual(TEXT("No invalid entries"), Result.InvalidEntryCount, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsUnknownAndMissingTest, "CenizaYLuz.Logic.Settings.UnknownAndMissingKeys", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsUnknownAndMissingTest::RunTest(const FString& Parameters)
{
	const FSettings Defaults;

	// Unknown keys are ignored and counted; they do not corrupt.
	const FSettingsParseResult Unknown = ParseSettings(TEXT("version=1\nquality=1\nfuture_option=7\nanother=abc\n"));
	TestFalse(TEXT("Unknown keys are not corruption"), Unknown.bWasCorrupt);
	TestEqual(TEXT("Two unknown keys"), Unknown.UnknownEntryCount, 2);
	TestEqual(TEXT("Known key still read"), Unknown.Settings.Quality, 1);

	// Only the version: everything else comes from the defaults.
	const FSettingsParseResult OnlyVersion = ParseSettings(TEXT("version=1"));
	TestFalse(TEXT("Only a version is valid"), OnlyVersion.bWasCorrupt);
	TestTrue(TEXT("All defaults"), OnlyVersion.Settings == Defaults);
	TestEqual(TEXT("Every other setting is missing"), OnlyVersion.MissingEntryCount, 18);

	// Some missing: the rest are read.
	const FSettingsParseResult Some = ParseSettings(TEXT("version=1\nreduce_motion=1\ntext_size=2\n"));
	TestTrue(TEXT("Present bool"), Some.Settings.bReduceMotion);
	TestEqual(TEXT("Present enum"), Some.Settings.TextSize, ETextSize::ExtraLarge);
	TestEqual(TEXT("Missing keeps default"), Some.Settings.Sensitivity, SettingsLimits::Sensitivity.Default);
	TestEqual(TEXT("Sixteen missing"), Some.MissingEntryCount, 16);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSettingsFormatLeniencyTest, "CenizaYLuz.Logic.Settings.CommentsSpacesAndLineEndings", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsFormatLeniencyTest::RunTest(const FString& Parameters)
{
	const FSettingsParseResult Result = ParseSettings(TEXT("# note\r\n\r\n  version = 1 \r\n\tquality=3\r\n# quality=0\r\n"));
	TestFalse(TEXT("Not corrupt"), Result.bWasCorrupt);
	TestEqual(TEXT("Comments are skipped, spaces and CRLF tolerated"), Result.Settings.Quality, 3);
	TestEqual(TEXT("No invalid entries"), Result.InvalidEntryCount, 0);

	// Repeated key: the first wins and the repeat is counted.
	const FSettingsParseResult Repeated = ParseSettings(TEXT("version=1\nquality=1\nquality=3\n"));
	TestEqual(TEXT("First repeat wins"), Repeated.Settings.Quality, 1);
	TestEqual(TEXT("Repeat is counted"), Repeated.InvalidEntryCount, 1);

	// A line without '=' and an over-long value are counted and skipped.
	const FString LongValue = FString::ChrN(SettingsMaxTokenLength + 1, TEXT('7'));
	const FSettingsParseResult Bad = ParseSettings(FString::Printf(TEXT("version=1\nnonsense line\nquality=%s\nfov=90\n"), *LongValue));
	TestFalse(TEXT("Bad lines do not corrupt"), Bad.bWasCorrupt);
	TestEqual(TEXT("Two bad lines"), Bad.InvalidEntryCount, 2);
	TestEqual(TEXT("Good line still read"), Bad.Settings.FieldOfView, 90.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsSanitizeTest, "CenizaYLuz.Logic.Settings.Sanitize", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsSanitizeTest::RunTest(const FString& Parameters)
{
	FSettings Wild;
	Wild.Version = 42;
	Wild.Quality = 100;
	Wild.ResolutionWidth = -5;
	Wild.ResolutionHeight = 1000000;
	Wild.WindowMode = static_cast<EWindowMode>(200);
	Wild.FpsLimit = 10;
	Wild.MasterVolume = 9.0f;
	Wild.MusicVolume = -9.0f;
	Wild.Sensitivity = 0.0f;
	Wild.TextSize = static_cast<ETextSize>(77);
	Wild.Colorblind = static_cast<EColorblindMode>(77);
	Wild.FieldOfView = 5.0f;

	const FSettings Clean = SanitizeSettings(Wild);
	TestTrue(TEXT("Sanitized settings are inside the ranges"), InRange(Clean));
	TestEqual(TEXT("Version is the current one"), Clean.Version, SettingsVersion);
	TestEqual(TEXT("Quality clamped"), Clean.Quality, SettingsLimits::Quality.Max);
	TestEqual(TEXT("Cap 1-29 becomes the minimum cap"), Clean.FpsLimit, SettingsLimits::FpsLimitMinActive);
	TestEqual(TEXT("Window mode clamped"), static_cast<int32>(Clean.WindowMode), SettingsLimits::WindowMode.Max);

	FSettings NoCap;
	NoCap.FpsLimit = 0;
	TestEqual(TEXT("Zero (no cap) is kept"), SanitizeSettings(NoCap).FpsLimit, 0);

	// What is written is always valid, even if the caller passed rubbish.
	const FSettingsParseResult Round = ParseSettings(SerializeSettings(Wild));
	TestFalse(TEXT("Serializing rubbish still gives a readable text"), Round.bWasCorrupt);
	TestEqual(TEXT("Nothing invalid was written"), Round.InvalidEntryCount, 0);
	TestTrue(TEXT("And it reads back as the sanitized value"), Round.Settings == Clean);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsCompleteTextTest, "CenizaYLuz.Logic.Settings.OnlyAWholeTextIsComplete", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsCompleteTextTest::RunTest(const FString& Parameters)
{
	for (const FSettings& Settings : {FSettings(), MakeCustomSettings()})
	{
		const FString Text = SerializeSettings(Settings);
		TestTrue(TEXT("What was written is complete"), IsCompleteSettingsText(Text));

		// A cut anywhere, inside the last value too.
		int32 Accepted = 0;
		for (int32 Length = 0; Length < Text.Len(); ++Length)
		{
			Accepted += IsCompleteSettingsText(Text.Left(Length)) ? 1 : 0;
		}
		TestEqual(TEXT("No shorter text is complete"), Accepted, 0);
		TestFalse(TEXT("Nor a longer one"), IsCompleteSettingsText(Text + TEXT("quality=1\n")));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
