#include "CenizaBalance.h"
#include "CenizaDataRows.h"
#include "CenizaCharacterAssets.h"
#include "CenizaDisplaySettings.h"
#include "CenizaTextFormat.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableCore.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags CombatTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const TCHAR* const CombatTestTextsPath = TEXT("/Game/Data/ST_Texts.ST_Texts");

	/** Every key of the String Table the screens and the debug panel ask for. */
	constexpr const TCHAR* ScreenTextKeys[] = {TEXT("Action.Attack"), TEXT("Action.Back"), TEXT("Action.CamDown"), TEXT("Action.CamLeft"),
		TEXT("Action.CamRight"), TEXT("Action.CamUp"), TEXT("Action.Dash"), TEXT("Action.Dodge"), TEXT("Action.Forward"),
		TEXT("Action.Interact"), TEXT("Action.Inventory"), TEXT("Action.Left"), TEXT("Action.LockOn"), TEXT("Action.Mute"),
		TEXT("Action.Pause"), TEXT("Action.Pulse"), TEXT("Action.Right"), TEXT("Action.Walk"), TEXT("Controls.Attack.Action"),
		TEXT("Controls.Attack.Key"), TEXT("Controls.Camera.Action"), TEXT("Controls.Camera.Key"), TEXT("Controls.Dash.Action"),
		TEXT("Controls.Dash.Key"), TEXT("Controls.Dodge.Action"), TEXT("Controls.Dodge.Key"), TEXT("Controls.Interact.Action"),
		TEXT("Controls.Interact.Key"), TEXT("Controls.Inventory.Action"), TEXT("Controls.Inventory.Key"), TEXT("Controls.LockOn.Action"),
		TEXT("Controls.LockOn.Key"), TEXT("Controls.Move.Action"), TEXT("Controls.Move.Key"), TEXT("Controls.Mute.Action"),
		TEXT("Controls.Mute.Key"), TEXT("Controls.Pause.Action"), TEXT("Controls.Pause.Key"), TEXT("Controls.Pulse.Action"),
		TEXT("Controls.Pulse.Key"), TEXT("Controls.Walk.Action"), TEXT("Controls.Walk.Key"), TEXT("Debug.Fps"), TEXT("Debug.Title"),
		TEXT("Game.Title"), TEXT("Hud.DummyName"), TEXT("Hud.Health"), TEXT("Hud.HeartsLabel"), TEXT("Hud.LockOn"), TEXT("Hud.LockOnHint"),
		TEXT("Hud.WaveStarted"), TEXT("Hud.WaveCleared"), TEXT("Hud.Wave"), TEXT("Hud.Enemies"), TEXT("Arena.Completed"),
		TEXT("Death.Title"), TEXT("Death.Text"), TEXT("Death.ArenaText"), TEXT("Death.Retry"), TEXT("Death.ToStart"), TEXT("Menu.Arena"),
		TEXT("Menu.Arena.Hint"), TEXT("Settings.DamageTaken"), TEXT("Settings.DamageTaken.Normal"), TEXT("Settings.DamageTaken.Reduced"),
		TEXT("Settings.Help.DamageTaken"), TEXT("Menu.Quit"), TEXT("Menu.QuitConfirm"), TEXT("Menu.QuitNo"), TEXT("Menu.QuitYes"),
		TEXT("Menu.Settings"), TEXT("Menu.Start"), TEXT("Notice.Content"), TEXT("Notice.ContentTitle"), TEXT("Notice.Continue"),
		TEXT("Notice.Light"), TEXT("Notice.LightTitle"), TEXT("Notice.NoTimer"), TEXT("Notice.Title"), TEXT("Pause.Controls"),
		TEXT("Pause.FocusLost"), TEXT("Pause.Resume"), TEXT("Pause.Settings"), TEXT("Pause.Title"), TEXT("Pause.ToStart"),
		TEXT("Pause.ToStartConfirm"), TEXT("Pause.ToStartNo"), TEXT("Pause.ToStartYes"), TEXT("Select.Back"), TEXT("Select.Confirm"),
		TEXT("Select.Hint"), TEXT("Select.Title"), TEXT("Settings.Back"), TEXT("Settings.ColorBlind"),
		TEXT("Settings.ColorBlind.Deuteranopia"), TEXT("Settings.ColorBlind.Off"), TEXT("Settings.ColorBlind.Protanopia"),
		TEXT("Settings.ColorBlind.Tritanopia"), TEXT("Settings.Corrupt"), TEXT("Settings.Fov"), TEXT("Settings.FovUnit"),
		TEXT("Settings.FpsLimit"), TEXT("Settings.FpsLimit.Auto"), TEXT("Settings.FpsLimit.Off"), TEXT("Settings.FpsLimit.Saver"),
		TEXT("Settings.FpsLimit.Value"), TEXT("Settings.Help.ColorBlind"), TEXT("Settings.Help.Fov"), TEXT("Settings.Help.ReduceFlashing"),
		TEXT("Settings.Help.ReduceMotion"), TEXT("Settings.Help.TextSize"), TEXT("Settings.InvertX"), TEXT("Settings.InvertY"),
		TEXT("Settings.Music"), TEXT("Settings.Muted"), TEXT("Settings.Off"), TEXT("Settings.On"), TEXT("Settings.Quality"),
		TEXT("Settings.Quality.Epic"), TEXT("Settings.Quality.High"), TEXT("Settings.Quality.Low"), TEXT("Settings.Quality.Medium"),
		TEXT("Settings.Rebind.Cancel"), TEXT("Settings.Rebind.Conflict"), TEXT("Settings.Rebind.Prompt"), TEXT("Settings.Rebind.Replace"),
		TEXT("Settings.Rebind.Unbound"), TEXT("Settings.ReduceFlashing"), TEXT("Settings.ReduceMotion"), TEXT("Settings.Reset"),
		TEXT("Settings.ResetControls"), TEXT("Settings.Resolution"), TEXT("Settings.SaveFailed"), TEXT("Settings.Sensitivity"),
		TEXT("Settings.Tab.Accessibility"), TEXT("Settings.Tab.Audio"), TEXT("Settings.Tab.Controls"), TEXT("Settings.Tab.Graphics"),
		TEXT("Settings.TextSize"), TEXT("Settings.TextSize.Large"), TEXT("Settings.TextSize.Normal"), TEXT("Settings.TextSize.XLarge"),
		TEXT("Settings.Title"), TEXT("Settings.VSync"), TEXT("Settings.Volume.Effects"), TEXT("Settings.Volume.Master"),
		TEXT("Settings.WindowMode"), TEXT("Settings.WindowMode.Borderless"), TEXT("Settings.WindowMode.Fullscreen"),
		TEXT("Settings.WindowMode.Windowed"), TEXT("Pause.Inventory"), TEXT("Pause.GamepadLost"), TEXT("Pause.ToStartLoss"),
		TEXT("Pause.ToStartArena"), TEXT("Settings.HudAlways"), TEXT("Settings.DialogueSpeed"), TEXT("Settings.DialogueSpeed.Slow"),
		TEXT("Settings.DialogueSpeed.Normal"), TEXT("Settings.DialogueSpeed.Instant"), TEXT("Settings.ReadNotice"),
		TEXT("Settings.ResetConfirm"), TEXT("Settings.ResetYes"), TEXT("Settings.ResetControlsConfirm"), TEXT("Settings.Help.Quality"),
		TEXT("Settings.Help.Resolution"), TEXT("Settings.Help.WindowMode"), TEXT("Settings.Help.VSync"), TEXT("Settings.Help.FpsLimit"),
		TEXT("Settings.Help.Master"), TEXT("Settings.Help.Music"), TEXT("Settings.Help.Effects"), TEXT("Settings.Help.Muted"),
		TEXT("Settings.Help.Sensitivity"), TEXT("Settings.Help.InvertX"), TEXT("Settings.Help.InvertY"),
		TEXT("Settings.Help.ResetControls"), TEXT("Settings.Help.Binding"), TEXT("Settings.Help.HudAlways"),
		TEXT("Settings.Help.DialogueSpeed"), TEXT("Settings.Help.ReadNotice"), TEXT("Settings.Help.Reset"), TEXT("Settings.Help.ClearData"),
		TEXT("Format.Resolution"), TEXT("Format.Percent")};
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaCombatBalanceTest, "CenizaYLuz.Combat.Balance.RowsAndRanges", CombatTestFlags)
bool FCenizaCombatBalanceTest::RunTest(const FString& Parameters)
{
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, CenizaBalance::BalanceTablePath);
	if (!TestNotNull(TEXT("DT_Balance loads"), Table))
	{
		return false;
	}

	// The player's tuning now holds the combo and the numbers that used to be constants in code.
	FCenizaPlayerTuning Tuning;
	TArray<FName> Missing;
	TestTrue(TEXT("The tuning loads with no missing rows"), CenizaBalance::LoadPlayerTuning(Table, Tuning, &Missing));
	TestEqual(TEXT("Nothing is missing"), Missing.Num(), 0);
	TestTrue(TEXT("Capsule and probe sizes come from the data"), Tuning.CapsuleHalfHeight > 0.0f && Tuning.CameraProbeRadius > 0.0f);
	TestTrue(TEXT("Look speeds come from the data"), Tuning.Input.MouseRadiansPerCount > 0.0 && Tuning.Input.LookRadiansPerSecond > 0.0);
	TestTrue(TEXT("The stick dead zone is a fraction"), Tuning.Input.StickDeadZone >= 0.0f && Tuning.Input.StickDeadZone < 1.0f);
	TestTrue(TEXT("The dodge buffer is short"), Tuning.Player.DodgeInputBuffer >= 0.0 && Tuning.Player.DodgeInputBuffer <= 0.5);
	TestTrue(TEXT("A swing slows the walk down without stopping it"),
		Tuning.Player.AttackMoveFactor > 0.0 && Tuning.Player.AttackMoveFactor <= 1.0);

	const Ceniza::FComboParams& Combo = Tuning.Player.Combo;
	TestTrue(TEXT("The combo buffer and recovery are short"),
		Combo.InputBuffer >= 0.0 && Combo.InputBuffer <= 1.0 && Combo.Recovery >= 0.0 && Combo.Recovery <= 1.0);
	for (int32 Index = 0; Index < Ceniza::ComboStepCount; ++Index)
	{
		const Ceniza::FComboStepParams& Step = Combo.Steps[Index];
		const FString Name = FString::Printf(TEXT("Swing %d"), Index + 1);
		TestTrue(*(Name + TEXT(": the blade is on inside the swing")),
			Step.HitFrom >= 0.0 && Step.HitFrom < Step.HitTo && Step.HitTo <= Step.Duration);
		TestTrue(*(Name + TEXT(": the chain window is inside the swing")), Step.ChainFrom >= 0.0 && Step.ChainFrom <= Step.Duration);
		TestTrue(*(Name + TEXT(": the chain window opens after the blade has started")), Step.ChainFrom >= Step.HitFrom);
		TestTrue(*(Name + TEXT(": it hurts, reaches and has an arc")),
			Step.Damage > 0.0 && Step.Range > 0.0 && Step.HalfArc > 0.0 && Step.HalfArc <= UE_DOUBLE_PI);
		TestTrue(*(Name + TEXT(": the lunge is not negative")), Step.Lunge >= 0.0);
	}
	TestEqual(TEXT("The last swing cannot chain (the window ends with it)"), Combo.Steps[2].ChainFrom, Combo.Steps[2].Duration);

	Ceniza::FDummyParams Dummy;
	TestTrue(TEXT("The dummy's numbers load"), CenizaBalance::LoadDummyParams(Table, Dummy, &Missing));
	TestTrue(TEXT("The dummy has health and a size"), Dummy.MaxHealth > 0.0 && Dummy.Radius > 0.0);
	TestTrue(TEXT("The dummy stands up again"), Dummy.ResetDelay >= 0.0);

	FCenizaFeedbackTuning Feedback;
	TestTrue(TEXT("The feedback numbers load"), CenizaBalance::LoadFeedbackTuning(Table, Feedback, &Missing));
	TestTrue(TEXT("At most 3 flashes a second"), Feedback.MaxFlashesPerSecond >= 0 && Feedback.MaxFlashesPerSecond <= 3);
	TestTrue(TEXT("The flash is short"), Feedback.FlashDuration > 0.0 && Feedback.FlashDuration <= 0.5);
	TestTrue(TEXT("The shake is small and short"), Feedback.Shake.Strength >= 0.0 && Feedback.Shake.Strength <= 30.0 &&
													   Feedback.Shake.Duration >= 0.0 && Feedback.Shake.Duration <= 1.0);

	// Missing rows are reported by name, never half-used.
	UDataTable* Empty = NewObject<UDataTable>(GetTransientPackage());
	Empty->RowStruct = FCenizaBalanceRow::StaticStruct();
	TArray<FName> AllMissing;
	Ceniza::FDummyParams Unused;
	TestFalse(TEXT("An empty table fails for the dummy"), CenizaBalance::LoadDummyParams(Empty, Unused, &AllMissing));
	TestEqual(TEXT("Every dummy row is reported"), AllMissing.Num(), CenizaBalance::GetRequiredDummyRows().Num());
	AllMissing.Reset();
	FCenizaFeedbackTuning UnusedFeedback;
	TestFalse(TEXT("An empty table fails for the feedback"), CenizaBalance::LoadFeedbackTuning(Empty, UnusedFeedback, &AllMissing));
	TestEqual(TEXT("Every feedback row is reported"), AllMissing.Num(), CenizaBalance::GetRequiredFeedbackRows().Num());
	AllMissing.Reset();
	FCenizaInputTuning UnusedInput;
	TestFalse(TEXT("An empty table fails for the input"), CenizaBalance::LoadInputTuning(Empty, UnusedInput, &AllMissing));
	TestEqual(TEXT("Every input row is reported"), AllMissing.Num(), CenizaBalance::GetRequiredInputRows().Num());

	// Every required row exists in the data.
	const auto CheckRows = [this, Table](TConstArrayView<const TCHAR*> Rows)
	{
		for (const TCHAR* Row : Rows)
		{
			TestNotNull(
				*FString::Printf(TEXT("Row %s exists"), Row), Table->FindRow<FCenizaBalanceRow>(FName(Row), TEXT("CombatBalance"), false));
		}
	};
	CheckRows(CenizaBalance::GetRequiredDummyRows());
	CheckRows(CenizaBalance::GetRequiredFeedbackRows());
	CheckRows(CenizaBalance::GetRequiredInputRows());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaScreenTextsTest, "CenizaYLuz.Combat.Texts.ScreensAndKeyHints", CombatTestFlags)
bool FCenizaScreenTextsTest::RunTest(const FString& Parameters)
{
	const UStringTable* Texts = LoadObject<UStringTable>(nullptr, CombatTestTextsPath);
	if (!TestNotNull(TEXT("ST_Texts loads"), Texts))
	{
		return false;
	}
	const FStringTableConstRef Table = Texts->GetStringTable();

	// Every text the screens ask for exists and is not empty.
	for (const TCHAR* Key : ScreenTextKeys)
	{
		FString Source;
		const bool bFound = Table->GetSourceString(FTextKey(Key), Source);
		TestTrue(*FString::Printf(TEXT("Text %s exists"), Key), bFound && !Source.IsEmpty());
	}

	// Every text with `{Key}` markers is one the helper knows how to fill, and after filling no marker is left.
	const Ceniza::FInputBindings Bindings = Ceniza::MakeDefaultBindings();
	int32 WithMarkers = 0;
	Table->EnumerateSourceStrings(
		[&](const FTextKey& Key, const FString& Source)
		{
			if (!Source.Contains(TEXT("{Key")))
			{
				return true;
			}
			++WithMarkers;
			const FString KeyName = Key.ToString();
			Ceniza::FKeyHintSource Sources[Ceniza::MaxKeyHints];
			TestTrue(*FString::Printf(TEXT("Text %s has key sources"), *KeyName), Ceniza::GetKeyHintSources(KeyName, Sources) > 0);
			for (const bool bGamepad : {false, true})
			{
				const FString Shown =
					Ceniza::FormatKeyHint(KeyName, Source, Bindings, bGamepad, [](const FString& Name) { return Name; }, TEXT("-"));
				TestFalse(
					*FString::Printf(TEXT("Text %s has no marker left (%s)"), *KeyName, bGamepad ? TEXT("gamepad") : TEXT("keyboard")),
					Shown.Contains(TEXT("{Key")));
			}
			return true;
		});
	TestTrue(TEXT("The table has texts with key markers"), WithMarkers >= 30);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaDummyAssetsTest, "CenizaYLuz.Combat.Assets.DummyMeshHasHitFlash", CombatTestFlags)
bool FCenizaDummyAssetsTest::RunTest(const FString& Parameters)
{
	const UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, CenizaCharacterAssets::DummyMeshPath);
	if (!TestNotNull(TEXT("The dummy mesh loads"), Mesh))
	{
		return false;
	}
	TestTrue(TEXT("The dummy is about 191 cm tall"), FMath::IsNearlyEqual(Mesh->GetBounds().BoxExtent.Z * 2.0, 191.0, 5.0));
	TestTrue(TEXT("The dummy stands on its origin"), FMath::Abs(Mesh->GetBounds().Origin.Z - Mesh->GetBounds().BoxExtent.Z) < 5.0);

	const FName HitFlash(TEXT("HitFlash"));
	int32 WithParameter = 0;
	for (const FStaticMaterial& Slot : Mesh->GetStaticMaterials())
	{
		TArray<FMaterialParameterInfo> Infos;
		TArray<FGuid> Ids;
		if (Slot.MaterialInterface)
		{
			Slot.MaterialInterface->GetAllScalarParameterInfo(Infos, Ids);
		}
		for (const FMaterialParameterInfo& Info : Infos)
		{
			WithParameter += Info.Name == HitFlash ? 1 : 0;
		}
	}
	TestTrue(TEXT("At least one material of the dummy has the HitFlash parameter"), WithParameter > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaDisplayModeTest, "CenizaYLuz.Combat.Settings.WindowModeMapping", CombatTestFlags)
bool FCenizaDisplayModeTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Fullscreen"), CenizaDisplay::ToEngineWindowMode(Ceniza::EWindowMode::Fullscreen), ::EWindowMode::Fullscreen);
	TestEqual(TEXT("Borderless window is the engine's windowed fullscreen"),
		CenizaDisplay::ToEngineWindowMode(Ceniza::EWindowMode::Borderless), ::EWindowMode::WindowedFullscreen);
	TestEqual(TEXT("Windowed"), CenizaDisplay::ToEngineWindowMode(Ceniza::EWindowMode::Windowed), ::EWindowMode::Windowed);

	// Applying the settings with no game window (tests, the editor) does nothing and does not crash.
	CenizaDisplay::Apply(Ceniza::FSettings());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
