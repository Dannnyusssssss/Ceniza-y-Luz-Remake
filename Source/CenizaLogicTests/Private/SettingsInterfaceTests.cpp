// Version 4 of the settings: the interface fields and the upgrade from every older version.

#include "CenizaSettings.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	/** The three fields of version 4 hold their defaults. */
	bool HasDefaultInterface(const FSettings& S)
	{
		return !S.bHudAlwaysVisible && S.DialogueSpeed == EDialogueSpeed::Normal && !S.bNoticeSeen;
	}

	FSettings MakeInterfaceSettings()
	{
		FSettings S;
		S.bHudAlwaysVisible = true;
		S.DialogueSpeed = EDialogueSpeed::Slow;
		S.bNoticeSeen = true;
		return S;
	}

	int32 CountLineBreaks(const FString& Text)
	{
		int32 Count = 0;
		for (const TCHAR C : Text)
		{
			Count += C == TEXT('\n') ? 1 : 0;
		}
		return Count;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSettingsInterfaceMigrationTest, "CenizaYLuz.Logic.Settings.MigrationToV4FromEveryVersion", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsInterfaceMigrationTest::RunTest(const FString& Parameters)
{
	// One small file per older version (test data only). Each carries one value that must survive the upgrade.
	struct FCase
	{
		int32 Version;
		const TCHAR* Text;
	};
	const FCase Cases[] = {
		{0, TEXT("version=0\nvolume=40\nquality=1\n")},
		{1, TEXT("version=1\nvolume_master=0.4\nquality=1\n")},
		{2, TEXT("version=2\nvolume_master=0.4\nquality=1\nbind_dodge=F;;Gamepad_FaceButton_Bottom;\n")},
		{3, TEXT("version=3\nvolume_master=0.4\nquality=1\ndamage_taken=1\n")},
	};

	for (const FCase& Case : Cases)
	{
		const FSettingsParseResult Result = ParseSettings(Case.Text);
		const FString Name = FString::Printf(TEXT("v%d"), Case.Version);
		TestFalse(Name + TEXT(": not corrupt"), Result.bWasCorrupt);
		TestTrue(Name + TEXT(": migrated"), Result.bMigrated);
		TestEqual(Name + TEXT(": source version"), Result.SourceVersion, Case.Version);
		TestEqual(Name + TEXT(": result version"), Result.Settings.Version, 4);
		TestEqual(Name + TEXT(": nothing invalid"), Result.InvalidEntryCount, 0);
		TestEqual(Name + TEXT(": old quality kept"), Result.Settings.Quality, 1);
		TestEqual(Name + TEXT(": old volume kept"), Result.Settings.MasterVolume, 0.4f);
		TestTrue(Name + TEXT(": interface defaults"), HasDefaultInterface(Result.Settings));

		// Once rewritten it is a current, complete file.
		const FString Rewritten = SerializeSettings(Result.Settings);
		TestTrue(Name + TEXT(": rewritten file is complete"), IsCompleteSettingsText(Rewritten));
		TestFalse(Name + TEXT(": rewritten file is not migrated again"), ParseSettings(Rewritten).bMigrated);
	}

	// What version 3 did have stays, and it does not count as missing the new fields.
	const FSettingsParseResult V3 = ParseSettings(TEXT("version=3\ndamage_taken=1\n"));
	TestEqual(TEXT("Damage setting kept"), V3.Settings.DamageTaken, EDamageTaken::Reduced);
	TestEqual(TEXT("No unknown keys"), V3.UnknownEntryCount, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsInterfaceRoundTripTest, "CenizaYLuz.Logic.Settings.InterfaceRoundTrip", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsInterfaceRoundTripTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Defaults: HUD hides, normal speed, notice not seen"), HasDefaultInterface(FSettings()));
	TestTrue(TEXT("The default speed is in range"), SettingsLimits::DialogueSpeed.Contains(SettingsLimits::DialogueSpeed.Default));

	for (const EDialogueSpeed Speed : {EDialogueSpeed::Slow, EDialogueSpeed::Normal, EDialogueSpeed::Instant})
	{
		FSettings Settings = MakeInterfaceSettings();
		Settings.DialogueSpeed = Speed;
		const FString Text = SerializeSettings(Settings);
		TestTrue(
			TEXT("Speed written as its number"), Text.Contains(FString::Printf(TEXT("\ndialogue_speed=%d\n"), static_cast<int32>(Speed))));
		TestTrue(TEXT("HUD written"), Text.Contains(TEXT("\nhud_always_visible=1\n")));
		TestTrue(TEXT("Notice written"), Text.Contains(TEXT("\nnotice_seen=1\n")));

		const FSettingsParseResult Back = ParseSettings(Text);
		TestTrue(TEXT("Read back unchanged"), Back.Settings == Settings);
		TestEqual(TEXT("Nothing missing"), Back.MissingEntryCount, 0);
		TestEqual(TEXT("Nothing unknown"), Back.UnknownEntryCount, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsInterfaceHostileTest, "CenizaYLuz.Logic.Settings.InterfaceHostileValues", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsInterfaceHostileTest::RunTest(const FString& Parameters)
{
	const TCHAR* const Lines[] = {TEXT("dialogue_speed=3"), TEXT("dialogue_speed=-1"), TEXT("dialogue_speed=Instant"),
		TEXT("dialogue_speed=1.5"), TEXT("dialogue_speed=99999999999999"), TEXT("dialogue_speed="), TEXT("hud_always_visible=2"),
		TEXT("hud_always_visible=yes"), TEXT("hud_always_visible=../../x"), TEXT("notice_seen=-1"), TEXT("notice_seen=seen"),
		TEXT("notice_seen=")};
	for (const TCHAR* Line : Lines)
	{
		const FSettingsParseResult Result = ParseSettings(FString::Printf(TEXT("version=%d\nquality=1\n%s\n"), SettingsVersion, Line));
		const FString Name = Line;
		TestFalse(Name + TEXT(": not corrupt"), Result.bWasCorrupt);
		TestEqual(Name + TEXT(": one invalid entry"), Result.InvalidEntryCount, 1);
		TestTrue(Name + TEXT(": its default"), HasDefaultInterface(Result.Settings));
		TestEqual(Name + TEXT(": the rest is read"), Result.Settings.Quality, 1);
	}

	// Repeated keys: the first one wins and each repeat is counted.
	const FSettingsParseResult Repeated = ParseSettings(FString::Printf(
		TEXT("version=%d\nnotice_seen=1\nnotice_seen=0\ndialogue_speed=2\ndialogue_speed=0\nhud_always_visible=1\nhud_always_visible=x\n"),
		SettingsVersion));
	TestTrue(TEXT("First notice wins"), Repeated.Settings.bNoticeSeen);
	TestEqual(TEXT("First speed wins"), Repeated.Settings.DialogueSpeed, EDialogueSpeed::Instant);
	TestTrue(TEXT("First HUD wins"), Repeated.Settings.bHudAlwaysVisible);
	TestEqual(TEXT("Three repeats"), Repeated.InvalidEntryCount, 3);

	// A repeated version line cannot swap the version.
	const FSettingsParseResult TwoVersions = ParseSettings(TEXT("version=4\nnotice_seen=1\nversion=0\n"));
	TestEqual(TEXT("First version wins"), TwoVersions.SourceVersion, 4);
	TestTrue(TEXT("And the file is read as that version"), TwoVersions.Settings.bNoticeSeen);

	// Out of range in memory is clamped before writing.
	FSettings Wild;
	Wild.DialogueSpeed = static_cast<EDialogueSpeed>(200);
	TestEqual(TEXT("Clamped to the highest"), SanitizeSettings(Wild).DialogueSpeed, EDialogueSpeed::Instant);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSettingsInterfaceDamagedTest, "CenizaYLuz.Logic.Settings.InterfaceDamagedOrCutFile", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsInterfaceDamagedTest::RunTest(const FString& Parameters)
{
	const FString Whole = SerializeSettings(MakeInterfaceSettings());

	// Binary garbage in an otherwise good file: nothing of it is trusted, so the notice shows again.
	const FSettingsParseResult Binary = ParseSettings(Whole + TEXT("\x01\x02\n"));
	TestTrue(TEXT("Binary: corrupt"), Binary.bWasCorrupt);
	TestTrue(TEXT("Binary: defaults"), Binary.Settings == FSettings());

	// Cut right before each new line: what is left is read, the rest takes its default, and the cut is detected.
	for (const TCHAR* Key : {TEXT("hud_always_visible="), TEXT("dialogue_speed="), TEXT("notice_seen=")})
	{
		const int32 At = Whole.Find(Key, ESearchCase::CaseSensitive);
		if (!TestTrue(FString(Key) + TEXT(" is written"), At != INDEX_NONE))
		{
			continue;
		}
		const FString Cut = Whole.Left(At);
		const FSettingsParseResult Result = ParseSettings(Cut);
		TestFalse(FString(Key) + TEXT(": a cut file is still readable"), Result.bWasCorrupt);
		TestFalse(FString(Key) + TEXT(": the notice was cut off"), Result.Settings.bNoticeSeen);
		TestFalse(FString(Key) + TEXT(": not complete"), IsCompleteSettingsText(Cut));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsInterfaceRestoreTest, "CenizaYLuz.Logic.Settings.RestoreKeepsTheNotice", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsInterfaceRestoreTest::RunTest(const FString& Parameters)
{
	FSettings Current = MakeInterfaceSettings();
	Current.Quality = 0;
	Current.bReduceMotion = true;

	const FSettings Restored = MakeRestoredSettings(Current);
	TestTrue(TEXT("The notice stays seen"), Restored.bNoticeSeen);
	FSettings Expected;
	Expected.bNoticeSeen = true;
	TestTrue(TEXT("Everything else is the default"), Restored == Expected);

	TestFalse(TEXT("Not seen stays not seen"), MakeRestoredSettings(FSettings()).bNoticeSeen);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsLongestTextTest, "CenizaYLuz.Logic.Settings.LongestTextFits", CENIZA_LOGIC_TEST_FLAGS)
bool FSettingsLongestTextTest::RunTest(const FString& Parameters)
{
	// The longest number in every field.
	FSettings Longest = MakeInterfaceSettings();
	Longest.Quality = SettingsLimits::Quality.Max;
	Longest.ResolutionWidth = SettingsLimits::ResolutionWidth.Max;
	Longest.ResolutionHeight = SettingsLimits::ResolutionHeight.Max;
	Longest.FpsLimit = SettingsLimits::FpsLimit.Max;
	Longest.FieldOfView = SettingsLimits::FieldOfView.Max;
	Longest.Sensitivity = SettingsLimits::Sensitivity.Max;
	const FString Text = SerializeSettings(Longest);

	// Then every binding line as long as the format allows: four key names of the maximum length.
	int32 Bound = Text.Len();
	for (int32 Index = 0; Index < GameActionCount; ++Index)
	{
		const FActionBinding& Binding = Longest.Bindings.Get(static_cast<EGameAction>(Index));
		Bound -= SerializeActionBinding(Binding).Len();
		Bound += BindingSlotCount * MaxKeyNameLength + (BindingSlotCount - 1);
	}
	// A file edited by hand on Windows has two characters per line break.
	const int32 BoundWithCrLf = Bound + CountLineBreaks(Text);

	AddInfo(FString::Printf(
		TEXT("Longest settings text: %d characters (%d with CRLF), limit %d."), Bound, BoundWithCrLf, SettingsMaxRawLength));
	TestTrue(TEXT("The longest text fits in the limit"), BoundWithCrLf <= SettingsMaxRawLength);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
