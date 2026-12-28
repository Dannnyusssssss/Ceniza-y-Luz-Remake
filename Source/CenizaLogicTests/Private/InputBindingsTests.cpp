#include "CenizaInputBindings.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindingsDefaultsTest, "CenizaYLuz.Logic.Bindings.Defaults", CENIZA_LOGIC_TEST_FLAGS)
bool FBindingsDefaultsTest::RunTest(const FString& Parameters)
{
	const FInputBindings Defaults = MakeDefaultBindings();
	TestTrue(TEXT("The defaults are valid: known keys, right device, no key twice, required actions bound"), AreBindingsValid(Defaults));
	TestTrue(TEXT("Sanitizing the defaults changes nothing"), SanitizeBindings(Defaults) == Defaults);

	// Keys taken from the web version's controls, adapted to desktop.
	TestEqual(TEXT("Forward"), Defaults.Get(EGameAction::MoveForward).Slots[0], FString(TEXT("W")));
	TestEqual(TEXT("Back"), Defaults.Get(EGameAction::MoveBack).Slots[0], FString(TEXT("S")));
	TestEqual(TEXT("Left"), Defaults.Get(EGameAction::MoveLeft).Slots[0], FString(TEXT("A")));
	TestEqual(TEXT("Right"), Defaults.Get(EGameAction::MoveRight).Slots[0], FString(TEXT("D")));
	TestEqual(TEXT("Walk with Shift"), Defaults.Get(EGameAction::Walk).Slots[0], FString(TEXT("LeftShift")));
	TestEqual(TEXT("Attack with the left button"), Defaults.Get(EGameAction::Attack).Slots[0], FString(TEXT("LeftMouseButton")));
	TestEqual(TEXT("Attack with J"), Defaults.Get(EGameAction::Attack).Slots[1], FString(TEXT("J")));
	TestEqual(TEXT("Dodge with Space"), Defaults.Get(EGameAction::Dodge).Slots[0], FString(TEXT("SpaceBar")));
	TestEqual(TEXT("Pause with Escape"), Defaults.Get(EGameAction::Pause).Slots[0], FString(TEXT("Escape")));
	TestEqual(TEXT("Pause with P"), Defaults.Get(EGameAction::Pause).Slots[1], FString(TEXT("P")));
	TestEqual(TEXT("Lock-on with the middle button"), Defaults.Get(EGameAction::LockOn).Slots[0], FString(TEXT("MiddleMouseButton")));

	// The gamepad has a dodge, an attack, an interaction and a pause.
	for (const EGameAction Action : {EGameAction::Attack, EGameAction::Dodge, EGameAction::Interact, EGameAction::Pause})
	{
		TestFalse(*FString::Printf(TEXT("%s has a gamepad button"), GetActionId(Action)),
			Defaults.Get(Action).Slots[KeyboardSlotCount].IsEmpty());
	}
	// Movement and camera use the sticks: no gamepad buttons there.
	TestTrue(TEXT("Movement has no gamepad slots"), Defaults.Get(EGameAction::MoveForward).Slots[KeyboardSlotCount].IsEmpty());
	TestFalse(TEXT("Movement gamepad slot is unavailable"), IsSlotAvailable(EGameAction::MoveForward, KeyboardSlotCount));
	TestTrue(TEXT("Attack gamepad slot is available"), IsSlotAvailable(EGameAction::Attack, KeyboardSlotCount));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindingsIdsAndKeysTest, "CenizaYLuz.Logic.Bindings.IdsAndKnownKeys", CENIZA_LOGIC_TEST_FLAGS)
bool FBindingsIdsAndKeysTest::RunTest(const FString& Parameters)
{
	// Action ids are unique, non-empty and read back.
	TSet<FString> Seen;
	for (int32 Index = 0; Index < GameActionCount; ++Index)
	{
		const EGameAction Action = static_cast<EGameAction>(Index);
		const FString Id = GetActionId(Action);
		TestFalse(TEXT("Action id is not empty"), Id.IsEmpty());
		TestFalse(*FString::Printf(TEXT("Action id %s is unique"), *Id), Seen.Contains(Id));
		Seen.Add(Id);
		EGameAction Back = EGameAction::Count;
		TestTrue(TEXT("Id reads back"), TryGetActionFromId(Id, Back) && Back == Action);
	}
	EGameAction Unused;
	TestFalse(TEXT("Unknown id"), TryGetActionFromId(TEXT("fly"), Unused));
	TestFalse(TEXT("Ids are case-sensitive"), TryGetActionFromId(TEXT("Dodge"), Unused));

	// Known keys are unique, short and never include the keys that are not game keys.
	TSet<FString> Keys;
	for (const TCHAR* Key : GetKnownKeyNames())
	{
		TestTrue(*FString::Printf(TEXT("Key %s is short enough"), Key), FCString::Strlen(Key) <= MaxKeyNameLength);
		TestFalse(*FString::Printf(TEXT("Key %s is listed once"), Key), Keys.Contains(Key));
		Keys.Add(Key);
	}
	const TCHAR* const Forbidden[] = {
		TEXT("LeftControl"), TEXT("RightControl"), TEXT("Tab"), TEXT("LeftAlt"), TEXT("RightAlt"), TEXT("Tilde")};
	for (const TCHAR* Key : Forbidden)
	{
		TestFalse(*FString::Printf(TEXT("%s is never a game key"), Key), IsKnownKey(Key));
	}
	TestFalse(TEXT("Case matters"), IsKnownKey(TEXT("leftshift")));
	TestFalse(TEXT("Empty is not a key"), IsKnownKey(TEXT("")));
	TestFalse(TEXT("Too long"), IsKnownKey(FString::ChrN(MaxKeyNameLength + 1, TEXT('A'))));
	TestTrue(TEXT("Gamepad prefix"), IsGamepadKey(TEXT("Gamepad_FaceButton_Top")));
	TestFalse(TEXT("A letter is not a gamepad key"), IsGamepadKey(TEXT("A")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindingsRebindTest, "CenizaYLuz.Logic.Bindings.Rebind", CENIZA_LOGIC_TEST_FLAGS)
bool FBindingsRebindTest::RunTest(const FString& Parameters)
{
	FInputBindings Bindings = MakeDefaultBindings();

	TestEqual(TEXT("A free key can be used"), SetBinding(Bindings, EGameAction::Dodge, 0, TEXT("F")), EBindResult::Ok);
	TestEqual(TEXT("It is stored"), Bindings.Get(EGameAction::Dodge).Slots[0], FString(TEXT("F")));
	TestTrue(TEXT("Still valid"), AreBindingsValid(Bindings));

	// The key that was left is free again.
	TestEqual(TEXT("The old key is free"), SetBinding(Bindings, EGameAction::Pulse, 1, TEXT("SpaceBar")), EBindResult::Ok);

	// Same key in the same slot is accepted (the UI may re-apply it).
	TestEqual(TEXT("Same key, same slot"), SetBinding(Bindings, EGameAction::Dodge, 0, TEXT("F")), EBindResult::Ok);

	// Gamepad slot with a gamepad button.
	TestEqual(TEXT("Gamepad button"), SetBinding(Bindings, EGameAction::Dodge, 2, TEXT("Gamepad_FaceButton_Right")), EBindResult::Ok);
	TestTrue(TEXT("Valid with the new buttons"), AreBindingsValid(Bindings));

	// Unbinding an optional action works.
	TestEqual(TEXT("Unbind Mute"), SetBinding(Bindings, EGameAction::Mute, 0, TEXT("")), EBindResult::Ok);
	TestTrue(TEXT("Mute is empty"), Bindings.Get(EGameAction::Mute).Slots[0].IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindingsRejectTest, "CenizaYLuz.Logic.Bindings.RejectsBadChanges", CENIZA_LOGIC_TEST_FLAGS)
bool FBindingsRejectTest::RunTest(const FString& Parameters)
{
	const FInputBindings Original = MakeDefaultBindings();
	FInputBindings Bindings = Original;

	struct FCase
	{
		EGameAction Action;
		int32 Slot;
		const TCHAR* Key;
		EBindResult Expected;
		const TCHAR* Why;
	};
	const FCase Cases[] = {
		{EGameAction::Dodge, 0, TEXT("LeftControl"), EBindResult::UnknownKey, TEXT("Ctrl is never a game key")},
		{EGameAction::Dodge, 0, TEXT("Tab"), EBindResult::UnknownKey, TEXT("Tab is never a game key")},
		{EGameAction::Dodge, 0, TEXT("Banana"), EBindResult::UnknownKey, TEXT("not a key")},
		{EGameAction::Dodge, 0, TEXT("spacebar"), EBindResult::UnknownKey, TEXT("wrong case")},
		{EGameAction::Dodge, 0, TEXT("Gamepad_FaceButton_Top"), EBindResult::WrongDevice, TEXT("gamepad button in a keyboard slot")},
		{EGameAction::Dodge, 2, TEXT("F"), EBindResult::WrongDevice, TEXT("keyboard key in a gamepad slot")},
		{EGameAction::Dodge, 0, TEXT("Escape"), EBindResult::ReservedKey, TEXT("Escape is for Pause")},
		{EGameAction::MoveForward, 2, TEXT("Gamepad_FaceButton_Top"), EBindResult::UnavailableSlot, TEXT("movement uses the stick")},
		{EGameAction::Dodge, 4, TEXT("F"), EBindResult::InvalidSlot, TEXT("slot out of range")},
		{EGameAction::Dodge, -1, TEXT("F"), EBindResult::InvalidSlot, TEXT("negative slot")},
		{EGameAction::Count, 0, TEXT("F"), EBindResult::InvalidSlot, TEXT("no such action")},
		{EGameAction::Attack, 1, TEXT("LeftMouseButton"), EBindResult::AlreadyBound, TEXT("same action, other slot")},
		{EGameAction::Dodge, 0, TEXT("W"), EBindResult::Conflict, TEXT("taken by another action")},
		{EGameAction::Dodge, 1, TEXT("SpaceBar"), EBindResult::AlreadyBound, TEXT("same action, other slot")},
		{EGameAction::Dodge, 0, TEXT(""), EBindResult::WouldLeaveRequiredEmpty, TEXT("dodge needs a key")},
		{EGameAction::MoveLeft, 0, TEXT(""), EBindResult::WouldLeaveRequiredEmpty, TEXT("movement needs a key")},
		{EGameAction::Pause, 2, TEXT(""), EBindResult::WouldLeaveRequiredEmpty, TEXT("pause needs a gamepad button")},
		{EGameAction::Interact, 2, TEXT(""), EBindResult::WouldLeaveRequiredEmpty, TEXT("interact needs a gamepad button")},
	};
	for (const FCase& Case : Cases)
	{
		const EBindResult Result = SetBinding(Bindings, Case.Action, Case.Slot, Case.Key);
		TestEqual(*FString::Printf(TEXT("%s"), Case.Why), Result, Case.Expected);
		TestTrue(*FString::Printf(TEXT("%s: nothing changed"), Case.Why), Bindings == Original);
	}

	// A required action may lose one key while another is left.
	TestEqual(TEXT("Attack can drop J"), SetBinding(Bindings, EGameAction::Attack, 1, TEXT("")), EBindResult::Ok);
	TestEqual(TEXT("But not the last one"), SetBinding(Bindings, EGameAction::Attack, 0, TEXT("")), EBindResult::WouldLeaveRequiredEmpty);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindingsConflictTest, "CenizaYLuz.Logic.Bindings.ConflictDetectionAndSwap", CENIZA_LOGIC_TEST_FLAGS)
bool FBindingsConflictTest::RunTest(const FString& Parameters)
{
	FInputBindings Bindings = MakeDefaultBindings();

	// The conflict says who has the key.
	FBindingConflict Conflict;
	TestEqual(
		TEXT("Check reports the conflict"), CheckBinding(Bindings, EGameAction::Dodge, 0, TEXT("E"), &Conflict), EBindResult::Conflict);
	TestTrue(TEXT("It is Interact, slot 0"), Conflict.Action == EGameAction::Interact && Conflict.Slot == 0);
	TestTrue(TEXT("Check changed nothing"), Bindings == MakeDefaultBindings());

	// Reject leaves everything as it was.
	FBindingConflict Rejected;
	TestEqual(
		TEXT("Reject"), SetBinding(Bindings, EGameAction::Dodge, 0, TEXT("E"), EConflictPolicy::Reject, &Rejected), EBindResult::Conflict);
	TestTrue(TEXT("Reject reports the holder"), Rejected.Action == EGameAction::Interact);
	TestTrue(TEXT("Reject changed nothing"), Bindings == MakeDefaultBindings());

	// Swap: Dodge gets E, Interact gets Space.
	TestEqual(TEXT("Swap"), SetBinding(Bindings, EGameAction::Dodge, 0, TEXT("E"), EConflictPolicy::Swap), EBindResult::Ok);
	TestEqual(TEXT("Dodge has E"), Bindings.Get(EGameAction::Dodge).Slots[0], FString(TEXT("E")));
	TestEqual(TEXT("Interact has Space"), Bindings.Get(EGameAction::Interact).Slots[0], FString(TEXT("SpaceBar")));
	TestTrue(TEXT("Still valid after the swap"), AreBindingsValid(Bindings));

	// Swap into an empty slot: the other action would lose its key. Fine for an optional action...
	FInputBindings Optional = MakeDefaultBindings();
	SetBinding(Optional, EGameAction::Mute, 0, TEXT(""));
	TestEqual(TEXT("Taking Q for Mute leaves Pulse without a key"),
		SetBinding(Optional, EGameAction::Mute, 0, TEXT("Q"), EConflictPolicy::Swap), EBindResult::Ok);
	TestTrue(TEXT("Pulse is empty now"), Optional.Get(EGameAction::Pulse).Slots[0].IsEmpty());
	TestTrue(TEXT("Still valid"), AreBindingsValid(Optional));

	// ...but not for a required one.
	FInputBindings Required = MakeDefaultBindings();
	SetBinding(Required, EGameAction::Mute, 0, TEXT(""));
	TestEqual(TEXT("Taking W for Mute would leave Forward without a key"),
		SetBinding(Required, EGameAction::Mute, 0, TEXT("W"), EConflictPolicy::Swap), EBindResult::WouldLeaveRequiredEmpty);
	TestEqual(TEXT("Nothing moved"), Required.Get(EGameAction::MoveForward).Slots[0], FString(TEXT("W")));

	// Swapping P and M works: Pause keeps a key.
	FInputBindings Other = MakeDefaultBindings();
	TestEqual(TEXT("Swap P and M"), SetBinding(Other, EGameAction::Mute, 0, TEXT("P"), EConflictPolicy::Swap), EBindResult::Ok);
	TestEqual(TEXT("Pause gets M"), Other.Get(EGameAction::Pause).Slots[1], FString(TEXT("M")));

	// Escape is reserved for Pause: another action cannot take it, not even by a swap.
	FInputBindings Esc = MakeDefaultBindings();
	TestEqual(TEXT("Escape is refused for Mute"), SetBinding(Esc, EGameAction::Mute, 0, TEXT("Escape"), EConflictPolicy::Swap),
		EBindResult::ReservedKey);
	TestTrue(TEXT("Nothing changed"), Esc == MakeDefaultBindings());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindingsRestoreTest, "CenizaYLuz.Logic.Bindings.RestoreDefaults", CENIZA_LOGIC_TEST_FLAGS)
bool FBindingsRestoreTest::RunTest(const FString& Parameters)
{
	const FInputBindings Defaults = MakeDefaultBindings();
	FInputBindings Bindings = Defaults;
	SetBinding(Bindings, EGameAction::Dodge, 0, TEXT("F"));
	SetBinding(Bindings, EGameAction::Attack, 1, TEXT("K"));
	SetBinding(Bindings, EGameAction::Mute, 0, TEXT(""));

	RestoreDefaultAction(Bindings, EGameAction::Dodge);
	TestTrue(TEXT("One action restored"), Bindings.Get(EGameAction::Dodge) == Defaults.Get(EGameAction::Dodge));
	TestEqual(TEXT("The others are untouched"), Bindings.Get(EGameAction::Attack).Slots[1], FString(TEXT("K")));
	TestTrue(TEXT("Valid"), AreBindingsValid(Bindings));

	RestoreDefaults(Bindings);
	TestTrue(TEXT("All restored"), Bindings == Defaults);

	// Restoring an action whose default key is now taken elsewhere is the caller's job: the set is checked as a whole.
	FInputBindings Taken = Defaults;
	SetBinding(Taken, EGameAction::Pulse, 0, TEXT("Q"));
	SetBinding(Taken, EGameAction::Dash, 0, TEXT("F"));
	SetBinding(Taken, EGameAction::Mute, 0, TEXT("R"));
	RestoreDefaultAction(Taken, EGameAction::Dash);
	TestFalse(TEXT("Dash back to R while Mute has R is detected as invalid"), AreBindingsValid(Taken));
	TestTrue(TEXT("Sanitizing fixes it"), AreBindingsValid(SanitizeBindings(Taken)));

	RestoreDefaultAction(Bindings, EGameAction::Count);
	TestTrue(TEXT("An invalid action is ignored"), Bindings == Defaults);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindingsSanitizeTest, "CenizaYLuz.Logic.Bindings.Sanitize", CENIZA_LOGIC_TEST_FLAGS)
bool FBindingsSanitizeTest::RunTest(const FString& Parameters)
{
	const FInputBindings Defaults = MakeDefaultBindings();

	// An action with a bad key goes back to its default; the rest is kept.
	FInputBindings Broken = Defaults;
	SetBinding(Broken, EGameAction::Pulse, 0, TEXT("G"));
	Broken.GetMutable(EGameAction::Dodge).Slots[0] = TEXT("Banana");
	const FInputBindings Clean = SanitizeBindings(Broken);
	TestTrue(TEXT("Valid"), AreBindingsValid(Clean));
	TestTrue(TEXT("Dodge back to default"), Clean.Get(EGameAction::Dodge) == Defaults.Get(EGameAction::Dodge));
	TestEqual(TEXT("Good change kept"), Clean.Get(EGameAction::Pulse).Slots[0], FString(TEXT("G")));

	// Empty bindings (a default-constructed value) get every required action back.
	const FInputBindings Empty;
	TestFalse(TEXT("Empty set is invalid (required actions have no keys)"), AreBindingsValid(Empty));
	TestTrue(TEXT("Sanitized empty set is valid"), AreBindingsValid(SanitizeBindings(Empty)));

	// A key shared by two actions: everything goes back to the standard set.
	FInputBindings Shared = Defaults;
	Shared.GetMutable(EGameAction::Pulse).Slots[0] = TEXT("E");
	TestFalse(TEXT("Shared key is invalid"), AreBindingsValid(Shared));
	TestTrue(TEXT("Shared key: back to the defaults"), SanitizeBindings(Shared) == Defaults);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindingsTextTest, "CenizaYLuz.Logic.Bindings.TextForm", CENIZA_LOGIC_TEST_FLAGS)
bool FBindingsTextTest::RunTest(const FString& Parameters)
{
	const FInputBindings Defaults = MakeDefaultBindings();
	for (int32 Index = 0; Index < GameActionCount; ++Index)
	{
		const EGameAction Action = static_cast<EGameAction>(Index);
		const FString Text = SerializeActionBinding(Defaults.Get(Action));
		FActionBinding Read;
		TestTrue(*FString::Printf(TEXT("%s reads back"), GetActionId(Action)), TryParseActionBinding(Action, Text, Read));
		TestTrue(*FString::Printf(TEXT("%s is identical"), GetActionId(Action)), Read == Defaults.Get(Action));
	}
	TestEqual(TEXT("Text form"), SerializeActionBinding(Defaults.Get(EGameAction::Attack)),
		FString(TEXT("LeftMouseButton;J;Gamepad_FaceButton_Left;")));

	// Bad texts are refused and leave the output alone.
	const FActionBinding Sentinel = Defaults.Get(EGameAction::Dodge);
	const TCHAR* Bad[] = {
		TEXT(""),
		TEXT("SpaceBar"),
		TEXT("SpaceBar;;;"),
		TEXT("SpaceBar;;Gamepad_FaceButton_Bottom;;"),
		TEXT(";;;"),
		TEXT("Banana;;;Gamepad_FaceButton_Bottom"),
		TEXT("SpaceBar;SpaceBar;Gamepad_FaceButton_Bottom;"),
		TEXT("Gamepad_FaceButton_Bottom;;SpaceBar;"),
		TEXT("Escape;;Gamepad_FaceButton_Bottom;"),
		TEXT("SpaceBar;;;;;;;;;;;;"),
	};
	for (const TCHAR* Text : Bad)
	{
		FActionBinding Out = Sentinel;
		TestFalse(*FString::Printf(TEXT("'%s' is refused"), Text), TryParseActionBinding(EGameAction::Dodge, Text, Out));
		TestTrue(*FString::Printf(TEXT("'%s' leaves the output alone"), Text), Out == Sentinel);
	}
	FActionBinding TooLong;
	TestFalse(TEXT("Too long"), TryParseActionBinding(EGameAction::Dodge, FString::ChrN(500, TEXT('A')), TooLong));

	// Worst case still fits the settings token limit.
	FActionBinding Widest;
	for (int32 Slot = 0; Slot < BindingSlotCount; ++Slot)
	{
		Widest.Slots[Slot] = FString::ChrN(MaxKeyNameLength, TEXT('x'));
	}
	TestTrue(TEXT("Widest line is within the limit"), SerializeActionBinding(Widest).Len() <= BindingSlotCount * MaxKeyNameLength + 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindingsCancelTest, "CenizaYLuz.Logic.Bindings.GivingUpACapture", CENIZA_LOGIC_TEST_FLAGS)
bool FBindingsCancelTest::RunTest(const FString& Parameters)
{
	for (int32 Slot = 0; Slot < BindingSlotCount; ++Slot)
	{
		TestTrue(TEXT("Escape always gives up"), IsCaptureCancel(Slot, TEXT("Escape")));
	}
	TestTrue(TEXT("The pad leaves a keyboard slot"), IsCaptureCancel(0, TEXT("Gamepad_FaceButton_Right")));
	TestTrue(TEXT("With Menu too"), IsCaptureCancel(1, TEXT("Gamepad_Special_Right")));
	TestFalse(TEXT("B can be bound in a gamepad slot"), IsCaptureCancel(2, TEXT("Gamepad_FaceButton_Right")));
	TestFalse(TEXT("And Menu"), IsCaptureCancel(3, TEXT("Gamepad_Special_Right")));
	TestFalse(TEXT("Any other key is the new one"), IsCaptureCancel(0, TEXT("K")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
