#include "CenizaTestFlags.h"
#include "CenizaTextFormat.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	/** Display names for the tests: the key name in brackets, so the tests do not depend on the engine's key names. */
	FString Show(const FString& KeyName)
	{
		return FString::Printf(TEXT("<%s>"), *KeyName);
	}

	const FString Empty(TEXT("-"));
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReplaceMarkersTest, "CenizaYLuz.Logic.Text.ReplaceMarkers", CENIZA_LOGIC_TEST_FLAGS)
bool FReplaceMarkersTest::RunTest(const FString& Parameters)
{
	const TArray<FMarkerValue> Values = {
		{TEXT("Key"), TEXT("W")}, {TEXT("Key2"), TEXT("A")}, {TEXT("Key3"), FString()}, {TEXT("Action"), TEXT("Atacar")}};

	TestEqual(TEXT("One marker"), ReplaceMarkers(TEXT("Pulsa {Key}"), Values, Empty), FString(TEXT("Pulsa W")));
	TestEqual(TEXT("Two markers"), ReplaceMarkers(TEXT("{Key} o {Key2}"), Values, Empty), FString(TEXT("W o A")));
	TestEqual(TEXT("A named marker that is not a key"), ReplaceMarkers(TEXT("Ya está en {Action}."), Values, Empty),
		FString(TEXT("Ya está en Atacar.")));
	TestEqual(TEXT("The same marker twice"), ReplaceMarkers(TEXT("{Key}{Key}"), Values, Empty), FString(TEXT("WW")));
	TestEqual(TEXT("Text with no markers is unchanged"), ReplaceMarkers(TEXT("Hola"), Values, Empty), FString(TEXT("Hola")));

	// Markers that are not in the list stay as they are (numbered ones belong to FText::Format).
	TestEqual(TEXT("Numbered marker stays"), ReplaceMarkers(TEXT("Oleada {0}"), Values, Empty), FString(TEXT("Oleada {0}")));
	TestEqual(TEXT("Unknown name stays"), ReplaceMarkers(TEXT("{Other} y {Key}"), Values, Empty), FString(TEXT("{Other} y W")));
	TestEqual(TEXT("Open brace stays"), ReplaceMarkers(TEXT("{Key"), Values, Empty), FString(TEXT("{Key")));
	TestEqual(TEXT("Empty braces stay"), ReplaceMarkers(TEXT("{} {Key}"), Values, Empty), FString(TEXT("{} W")));
	TestEqual(TEXT("Empty text"), ReplaceMarkers(FString(), Values, Empty), FString());

	// An empty value removes the marker and its separator: "J" instead of "J o ".
	TestEqual(TEXT("Empty second key after ' o '"), ReplaceMarkers(TEXT("{Key} o {Key3}"), Values, Empty), FString(TEXT("W")));
	TestEqual(TEXT("Empty key after a comma"), ReplaceMarkers(TEXT("{Key}, {Key3}, {Key2}"), Values, Empty), FString(TEXT("W, A")));
	TestEqual(TEXT("Empty key in the middle of a sentence"), ReplaceMarkers(TEXT("{Key}, Intro o {Key3} para seguir"), Values, Empty),
		FString(TEXT("W, Intro para seguir")));
	TestEqual(TEXT("Empty first key shows the 'unbound' text"), ReplaceMarkers(TEXT("{Key3} (mantener)"), Values, Empty),
		FString(TEXT("- (mantener)")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFormatKeyHintTest, "CenizaYLuz.Logic.Text.KeyHints", CENIZA_LOGIC_TEST_FLAGS)
bool FFormatKeyHintTest::RunTest(const FString& Parameters)
{
	FInputBindings Bindings = MakeDefaultBindings();

	// Keyboard: Attack has two keys, Dodge one, Move four.
	TestEqual(TEXT("Attack on the keyboard"),
		FormatKeyHint(TEXT("Controls.Attack.Key"), TEXT("{Key} o {Key2}"), Bindings, false, Show, Empty),
		FString(TEXT("<LeftMouseButton> o <J>")));
	TestEqual(TEXT("Dodge on the keyboard"), FormatKeyHint(TEXT("Controls.Dodge.Key"), TEXT("{Key}"), Bindings, false, Show, Empty),
		FString(TEXT("<SpaceBar>")));
	TestEqual(TEXT("Move: forward, left, back, right"),
		FormatKeyHint(TEXT("Controls.Move.Key"), TEXT("{Key}, {Key2}, {Key3}, {Key4}"), Bindings, false, Show, Empty),
		FString(TEXT("<W>, <A>, <S>, <D>")));
	TestEqual(TEXT("Pause on the keyboard"),
		FormatKeyHint(TEXT("Hud.LockedHint"), TEXT("{Key} o {Key2}: pausa"), Bindings, false, Show, Empty),
		FString(TEXT("<Escape> o <P>: pausa")));

	// Gamepad: the first gamepad button; the second slot is empty, so "o {Key2}" disappears.
	TestEqual(TEXT("Attack on the gamepad"),
		FormatKeyHint(TEXT("Controls.Attack.Key"), TEXT("{Key} o {Key2}"), Bindings, true, Show, Empty),
		FString(TEXT("<Gamepad_FaceButton_Left>")));
	TestEqual(TEXT("Pulse hint on the gamepad"), FormatKeyHint(TEXT("Hud.Pulse"), TEXT("Pulso ({Key})"), Bindings, true, Show, Empty),
		FString(TEXT("Pulso (<Gamepad_RightShoulder>)")));

	// A rebinding shows up at once.
	TestEqual(TEXT("Rebind dash to F"), SetBinding(Bindings, EGameAction::Dash, 0, TEXT("F")), EBindResult::Ok);
	TestEqual(TEXT("The hint follows the new key"), FormatKeyHint(TEXT("Hud.Dash"), TEXT("Impulso ({Key})"), Bindings, false, Show, Empty),
		FString(TEXT("Impulso (<F>)")));

	// Nothing bound shows the "unbound" text.
	FInputBindings Unbound = MakeDefaultBindings();
	Unbound.GetMutable(EGameAction::Mute).Slots[0] = FString();
	TestEqual(
		TEXT("Unbound key"), FormatKeyHint(TEXT("Controls.Mute.Key"), TEXT("{Key}"), Unbound, false, Show, Empty), FString(TEXT("-")));

	// Texts that show no keys are returned as they came.
	TestEqual(TEXT("Not a hint text"), FormatKeyHint(TEXT("Menu.Start"), TEXT("Empezar {Key}"), Bindings, false, Show, Empty),
		FString(TEXT("Empezar {Key}")));

	FKeyHintSource Sources[MaxKeyHints];
	TestEqual(TEXT("Move feeds four markers"), GetKeyHintSources(TEXT("Controls.Move.Key"), Sources), 4);
	TestEqual(TEXT("First marker is forward"), Sources[0].Action, EGameAction::MoveForward);
	TestEqual(TEXT("Attack feeds two markers"), GetKeyHintSources(TEXT("Controls.Attack.Key"), Sources), 2);
	TestEqual(TEXT("Second marker is the second attack key"), Sources[1].SlotOffset, 1);
	TestEqual(TEXT("Unknown text feeds none"), GetKeyHintSources(TEXT("Menu.Start"), Sources), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFormatDecimalTest, "CenizaYLuz.Logic.TextFormat.DecimalSeparator", CENIZA_LOGIC_TEST_FLAGS)
bool FFormatDecimalTest::RunTest(const FString& Parameters)
{
	const FString Comma(TEXT(","));
	TestEqual(TEXT("Two and a half with a comma"), FormatDecimal(2.5, 2, Comma), FString(TEXT("2,5")));
	TestEqual(TEXT("Whole numbers have no separator"), FormatDecimal(3.0, 2, Comma), FString(TEXT("3")));
	TestEqual(TEXT("Quarters of a heart"), FormatDecimal(2.75, 2, Comma), FString(TEXT("2,75")));
	TestEqual(TEXT("Rounds to the decimals asked"), FormatDecimal(0.333333, 2, Comma), FString(TEXT("0,33")));
	TestEqual(TEXT("Zero"), FormatDecimal(0.0, 2, Comma), FString(TEXT("0")));
	TestEqual(TEXT("No decimals asked"), FormatDecimal(2.6, 0, Comma), FString(TEXT("3")));
	TestEqual(TEXT("Another separator"), FormatDecimal(1.25, 2, FString(TEXT("."))), FString(TEXT("1.25")));
	TestEqual(TEXT("Negative zero is zero"), FormatDecimal(-0.001, 2, Comma), FString(TEXT("0")));
	TestEqual(TEXT("Not a number"), FormatDecimal(std::numeric_limits<double>::quiet_NaN(), 2, Comma), FString(TEXT("0")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlaceFormKeyTest, "CenizaYLuz.Logic.TextFormat.PlaceForms", CENIZA_LOGIC_TEST_FLAGS)
bool FPlaceFormKeyTest::RunTest(const FString& Parameters)
{
	const FName Name(TEXT("Zone.Bosque.Name"));
	TestEqual(TEXT("After 'go'"), PlaceFormKey(Name, EPlaceForm::To), FName(TEXT("Zone.Bosque.To")));
	TestEqual(TEXT("With its article"), PlaceFormKey(Name, EPlaceForm::The), FName(TEXT("Zone.Bosque.The")));
	TestEqual(TEXT("Another kind of key is left alone"), PlaceFormKey(TEXT("Menu.Arena"), EPlaceForm::To), FName(TEXT("Menu.Arena")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFormatWholeTest, "CenizaYLuz.Logic.TextFormat.WholeNumbers", CENIZA_LOGIC_TEST_FLAGS)
bool FFormatWholeTest::RunTest(const FString& Parameters)
{
	const FString Dot(TEXT("."));
	TestEqual(TEXT("Zero"), FormatWhole(0, Dot), FString(TEXT("0")));
	TestEqual(TEXT("Three figures"), FormatWhole(128, Dot), FString(TEXT("128")));
	TestEqual(TEXT("Four figures go together"), FormatWhole(1100, Dot), FString(TEXT("1100")));
	TestEqual(TEXT("The last one without separator"), FormatWhole(9999, Dot), FString(TEXT("9999")));
	TestEqual(TEXT("From ten thousand on"), FormatWhole(10000, Dot), FString(TEXT("10.000")));
	TestEqual(TEXT("Millions"), FormatWhole(1234567, Dot), FString(TEXT("1.234.567")));
	TestEqual(TEXT("Negative"), FormatWhole(-25000, Dot), FString(TEXT("-25.000")));
	TestEqual(TEXT("Another separator"), FormatWhole(12345, FString(TEXT(" "))), FString(TEXT("12 345")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
