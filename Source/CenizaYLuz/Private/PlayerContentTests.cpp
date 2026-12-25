#include "CenizaBalance.h"
#include "CenizaCharacterAssets.h"
#include "CenizaColorVision.h"
#include "CenizaDataRows.h"
#include "CenizaInputBindings.h"
#include "Engine/DataTable.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags PlayerTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaPlayerBalanceTest, "CenizaYLuz.Player.Balance.RowsAndRanges", PlayerTestFlags)

bool FCenizaPlayerBalanceTest::RunTest(const FString& Parameters)
{
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, CenizaBalance::BalanceTablePath);
	if (!TestNotNull(TEXT("DT_Balance loads"), Table))
	{
		return false;
	}
	for (const TCHAR* Row : CenizaBalance::GetRequiredPlayerRows())
	{
		TestNotNull(
			*FString::Printf(TEXT("Row %s exists"), Row), Table->FindRow<FCenizaBalanceRow>(FName(Row), TEXT("PlayerBalance"), false));
	}

	FCenizaPlayerTuning Tuning;
	TArray<FName> Missing;
	TestTrue(TEXT("The tuning loads with no missing rows"), CenizaBalance::LoadPlayerTuning(Table, Tuning, &Missing));
	TestEqual(TEXT("Nothing is missing"), Missing.Num(), 0);

	// Sense checks that the logic relies on.
	const Ceniza::FMovementParams& Move = Tuning.Player.Movement;
	TestTrue(TEXT("Walking is slower than running"), Move.WalkSpeed > 0.0 && Move.WalkSpeed < Move.RunSpeed);
	TestTrue(TEXT("Acceleration and braking are positive"), Move.Acceleration > 0.0 && Move.Deceleration > 0.0 && Move.TurnRate > 0.0);
	const Ceniza::FDodgeParams& Dodge = Tuning.Player.Dodge;
	TestTrue(TEXT("The roll has a duration"), Dodge.Duration > 0.0);
	TestTrue(TEXT("The invulnerability window is inside the roll"),
		Dodge.InvulnerableFrom >= 0.0 && Dodge.InvulnerableFrom < Dodge.InvulnerableTo && Dodge.InvulnerableTo <= Dodge.Duration);
	TestTrue(TEXT("The roll brakes"), Dodge.StartSpeed >= Dodge.EndSpeed);
	const Ceniza::FCameraParams& Camera = Tuning.Camera;
	TestTrue(TEXT("Camera distances are ordered"), Camera.MinDistance > 0.0 && Camera.MinDistance < Camera.Distance);
	TestTrue(TEXT("Camera pitch limits are ordered"), Camera.MinPitch < Camera.MaxPitch);
	TestTrue(
		TEXT("The initial pitch is inside the limits"), Camera.InitialPitch >= Camera.MinPitch && Camera.InitialPitch <= Camera.MaxPitch);
	TestTrue(TEXT("The camera moves back out at a positive rate"), Camera.ZoomOutRate > 0.0);
	TestTrue(TEXT("A wall brings the camera closer than a character does"),
		Camera.WallMinDistance >= 0.0 && Camera.WallMinDistance < Camera.MinDistance);
	TestTrue(TEXT("The target point rises between the two"),
		Camera.RaiseFullDistance < Camera.MinDistance && Camera.RaiseHeight > 0.0 && Camera.HideTop > 0.0 && Camera.HideRadius > 0.0);
	TestTrue(TEXT("The character cannot blink"), Camera.ShowInterval >= Ceniza::MinShowInterval && Camera.HideHysteresis > 0.0);
	TestTrue(TEXT("Over the head is out of the body"), Tuning.CameraTargetHeight + Camera.RaiseHeight > Camera.HideTop);
	TestTrue(TEXT("Capsule and target height are positive"), Tuning.CapsuleRadius > 0.0f && Tuning.CameraTargetHeight > 0.0f);

	// A table with a missing row is reported, never half-used.
	UDataTable* Empty = NewObject<UDataTable>(GetTransientPackage());
	Empty->RowStruct = FCenizaBalanceRow::StaticStruct();
	FCenizaPlayerTuning Unused;
	TArray<FName> AllMissing;
	TestFalse(TEXT("An empty table fails"), CenizaBalance::LoadPlayerTuning(Empty, Unused, &AllMissing));
	TestEqual(TEXT("Every required row is reported missing"), AllMissing.Num(), CenizaBalance::GetRequiredPlayerRows().Num());
	TestFalse(TEXT("No table fails"), CenizaBalance::LoadPlayerTuning(nullptr, Unused));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaAnimBalanceTest, "CenizaYLuz.Data.Balance.AnimAndFaceRows", PlayerTestFlags)

bool FCenizaAnimBalanceTest::RunTest(const FString& Parameters)
{
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, CenizaBalance::BalanceTablePath);
	if (!TestNotNull(TEXT("DT_Balance loads"), Table))
	{
		return false;
	}
	for (const TCHAR* Row : CenizaBalance::GetRequiredAnimRows())
	{
		TestNotNull(
			*FString::Printf(TEXT("Row %s exists"), Row), Table->FindRow<FCenizaBalanceRow>(FName(Row), TEXT("AnimBalance"), false));
	}

	FCenizaAnimTuning Tuning;
	TArray<FName> Missing;
	TestTrue(TEXT("The animation tuning loads with no missing rows"), CenizaBalance::LoadAnimTuning(Table, Tuning, &Missing));
	TestEqual(TEXT("Nothing is missing"), Missing.Num(), 0);

	TestTrue(TEXT("Fades are not negative and stay short"), Tuning.Anim.BlendLocomotion >= 0.0 && Tuning.Anim.BlendLocomotion <= 1.0 &&
																Tuning.Anim.BlendAction >= 0.0 && Tuning.Anim.BlendAction <= 1.0);
	TestTrue(TEXT("The action fade is not longer than the locomotion fade"), Tuning.Anim.BlendAction <= Tuning.Anim.BlendLocomotion);
	TestTrue(TEXT("Walking is slower than running"), Tuning.Anim.WalkSpeed > 0.0 && Tuning.Anim.WalkSpeed < Tuning.Anim.RunSpeed);
	TestTrue(TEXT("The blink interval is ordered"),
		Tuning.Face.BlinkIntervalMin > 0.0 && Tuning.Face.BlinkIntervalMin <= Tuning.Face.BlinkIntervalMax);
	TestTrue(TEXT("A blink is shorter than the wait between blinks"),
		Tuning.Face.BlinkDuration > 0.0 && Tuning.Face.BlinkDuration < Tuning.Face.BlinkIntervalMin);
	TestTrue(TEXT("Blinks stay under the 3 per second limit"), 1.0 / (Tuning.Face.BlinkIntervalMin + Tuning.Face.BlinkDuration) < 3.0);
	TestTrue(TEXT("The effort face is held a while"), Tuning.Face.EffortHold >= 0.0);

	UDataTable* Empty = NewObject<UDataTable>(GetTransientPackage());
	Empty->RowStruct = FCenizaBalanceRow::StaticStruct();
	FCenizaAnimTuning Unused;
	TArray<FName> AllMissing;
	TestFalse(TEXT("An empty table fails"), CenizaBalance::LoadAnimTuning(Empty, Unused, &AllMissing));
	TestEqual(TEXT("Every required row is reported missing"), AllMissing.Num(), CenizaBalance::GetRequiredAnimRows().Num());
	TestFalse(TEXT("No table fails"), CenizaBalance::LoadAnimTuning(nullptr, Unused));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaColorVisionTest, "CenizaYLuz.Player.Accessibility.ColorBlindFilter", PlayerTestFlags)

bool FCenizaColorVisionTest::RunTest(const FString& Parameters)
{
	using Ceniza::EColorblindMode;
	TestTrue(
		TEXT("Off is normal vision"), CenizaColorVision::ToEngineDeficiency(EColorblindMode::Off) == EColorVisionDeficiency::NormalVision);
	TestTrue(
		TEXT("Deuteranopia"), CenizaColorVision::ToEngineDeficiency(EColorblindMode::Deuteranopia) == EColorVisionDeficiency::Deuteranope);
	TestTrue(TEXT("Protanopia"), CenizaColorVision::ToEngineDeficiency(EColorblindMode::Protanopia) == EColorVisionDeficiency::Protanope);
	TestTrue(TEXT("Tritanopia"), CenizaColorVision::ToEngineDeficiency(EColorblindMode::Tritanopia) == EColorVisionDeficiency::Tritanope);
	TestTrue(TEXT("A value out of range is normal vision"),
		CenizaColorVision::ToEngineDeficiency(static_cast<EColorblindMode>(99)) == EColorVisionDeficiency::NormalVision);
	TestTrue(TEXT("The severity is inside the renderer's scale"),
		CenizaColorVision::DefaultSeverity >= 1 && CenizaColorVision::DefaultSeverity <= 10);
	// With no game window (tests, the editor) the filter is left alone and nothing crashes.
	TestFalse(TEXT("Nothing is applied without a game window"), CenizaColorVision::Apply(EColorblindMode::Deuteranopia));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaBindingKeysTest, "CenizaYLuz.Player.Input.KnownKeysAreEngineKeys", PlayerTestFlags)

bool FCenizaBindingKeysTest::RunTest(const FString& Parameters)
{
	// Every key name the logic accepts must be a real engine key, or a binding could silently do nothing.
	for (const TCHAR* Name : Ceniza::GetKnownKeyNames())
	{
		const FKey Key{FName(Name)};
		TestTrue(*FString::Printf(TEXT("%s is an engine key"), Name), Key.IsValid());
		if (Key.IsValid())
		{
			TestTrue(*FString::Printf(TEXT("%s is a button, not an axis"), Name), Key.IsDigital());
			TestEqual(*FString::Printf(TEXT("%s: gamepad prefix matches the engine's device"), Name), Key.IsGamepadKey(),
				Ceniza::IsGamepadKey(Name));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaCharacterAssetsTest, "CenizaYLuz.Player.Character.IdsAndAssets", PlayerTestFlags)

bool FCenizaCharacterAssetsTest::RunTest(const FString& Parameters)
{
	FName Canonical;
	TestTrue(TEXT("Alba resolves"), CenizaCharacterAssets::ResolveCharacterId(TEXT("Alba"), Canonical));
	TestEqual(TEXT("Alba keeps the row's spelling"), Canonical.ToString(), FString(TEXT("Alba")));
	TestTrue(TEXT("ciro in lower case resolves to Ciro"), CenizaCharacterAssets::ResolveCharacterId(TEXT("ciro"), Canonical));
	TestEqual(TEXT("It gives the row's spelling"), Canonical.ToString(), FString(TEXT("Ciro")));

	const TCHAR* const Rejected[] = {TEXT(""), TEXT("Nobody"), TEXT("../Ciro"), TEXT("Alba;Ciro"), TEXT("Alba "), TEXT("None")};
	for (const TCHAR* Bad : Rejected)
	{
		TestFalse(*FString::Printf(TEXT("'%s' is not a character"), Bad), CenizaCharacterAssets::ResolveCharacterId(FName(Bad), Canonical));
	}

	// The paths follow the character's id; the assets themselves are checked by CenizaYLuz.Character.Assets.*.
	const FCenizaCharacterAssetPaths Alba = CenizaCharacterAssets::MakePaths(TEXT("Alba"));
	TestEqual(TEXT("Alba's mesh"), Alba.Body, FString(TEXT("/Game/Characters/Alba/SK_Alba.SK_Alba")));
	TestEqual(TEXT("Alba's Blade material"), Alba.BladeMaterial, FString(TEXT("/Game/Materials/MI_Alba_Blade.MI_Alba_Blade")));
	TestEqual(TEXT("Ciro's hilt material"), CenizaCharacterAssets::MakePaths(TEXT("Ciro")).HiltMaterial,
		FString(TEXT("/Game/Materials/MI_Ciro_Hilt.MI_Ciro_Hilt")));
	TestEqual(TEXT("A shared clip"), CenizaCharacterAssets::ClipPath(Ceniza::EAnimClip::Attack2),
		FString(TEXT("/Game/Characters/Shared/Anims/A_Attack2.A_Attack2")));
	TestTrue(TEXT("Ciro is taller than Alba"),
		CenizaCharacterAssets::LoadHeightScale(TEXT("Ciro")) > CenizaCharacterAssets::LoadHeightScale(TEXT("Alba")));
	TestEqual(TEXT("A character that is not in the table has no scale"), CenizaCharacterAssets::LoadHeightScale(TEXT("Nobody")), 1.0f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
