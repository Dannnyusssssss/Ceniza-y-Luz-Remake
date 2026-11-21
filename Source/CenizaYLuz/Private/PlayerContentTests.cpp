#include "Animation/AnimSequence.h"
#include "CenizaBalance.h"
#include "CenizaCharacterAssets.h"
#include "CenizaDataRows.h"
#include "CenizaInputBindings.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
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

	// Both characters have all the provisional assets the player needs.
	for (const TCHAR* Id : {TEXT("Alba"), TEXT("Ciro")})
	{
		const FCenizaCharacterAssetPaths Paths = CenizaCharacterAssets::MakePaths(FName(Id));
		TestNotNull(*FString::Printf(TEXT("%s body"), Id), LoadObject<USkeletalMesh>(nullptr, *Paths.Body));
		TestNotNull(*FString::Printf(TEXT("%s face"), Id), LoadObject<USkeletalMesh>(nullptr, *Paths.Face));
		TestNotNull(*FString::Printf(TEXT("%s idle"), Id), LoadObject<UAnimSequence>(nullptr, *Paths.Idle));
		TestNotNull(*FString::Printf(TEXT("%s walk"), Id), LoadObject<UAnimSequence>(nullptr, *Paths.Walk));
		TestNotNull(*FString::Printf(TEXT("%s run"), Id), LoadObject<UAnimSequence>(nullptr, *Paths.Run));
		TestNotNull(*FString::Printf(TEXT("%s dodge"), Id), LoadObject<UAnimSequence>(nullptr, *Paths.Dodge));
		TestNotNull(*FString::Printf(TEXT("%s attack 1"), Id), LoadObject<UAnimSequence>(nullptr, *Paths.Attack1));
		TestNotNull(*FString::Printf(TEXT("%s attack 2"), Id), LoadObject<UAnimSequence>(nullptr, *Paths.Attack2));
		TestNotNull(*FString::Printf(TEXT("%s attack 3"), Id), LoadObject<UAnimSequence>(nullptr, *Paths.Attack3));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
