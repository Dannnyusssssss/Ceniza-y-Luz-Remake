#include "CenizaFixedStep.h"
#include "CenizaPlayerMotion.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	struct FFight
	{
		FPlayerMotion Motion;
		FPlayerParams Params = CenizaTest::PlayerParams();
		TArray<FLogicEvent> Events;
		FVector2D Position = FVector2D::ZeroVector;
		int64 StepIndex = 0;

		FFight() { Motion.Reset(0.0); }

		void Step(bool bAttack = false, bool bDodge = false, FVector2D Move = FVector2D::ZeroVector)
		{
			FPlayerIntent Intent;
			Intent.Move = Move;
			Intent.bAttack = bAttack;
			Intent.bDodge = bDodge;
			Motion.Step(Intent, 0.0, Params, ++StepIndex, Events);
			Position += Motion.GetVelocity() * FixedStepSeconds;
		}

		void Steps(int32 Count, FVector2D Move = FVector2D::ZeroVector)
		{
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Step(false, false, Move);
			}
		}

		int32 Count(ELogicEventType Type) const
		{
			int32 Total = 0;
			for (const FLogicEvent& Event : Events)
			{
				Total += Event.Type == Type ? 1 : 0;
			}
			return Total;
		}
	};
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerAttackMotionTest, "CenizaYLuz.Logic.PlayerCombat.LungeAndLocomotion", CENIZA_LOGIC_TEST_FLAGS)
bool FPlayerAttackMotionTest::RunTest(const FString& Parameters)
{
	FFight Fight;
	Fight.Step(true);
	TestEqual(TEXT("The first swing plays the first attack animation"), Fight.Motion.GetLocomotion(Fight.Params), ELocomotion::Attack1);
	TestEqual(TEXT("A swing started"), Fight.Count(ELogicEventType::ComboStepStarted), 1);
	TestTrue(TEXT("The swing lunges forward at the start"),
		Fight.Motion.GetVelocity().X > 240.0 && FMath::IsNearlyZero(Fight.Motion.GetVelocity().Y));

	Fight.Steps(20);
	TestEqual(TEXT("Still the first swing"), Fight.Motion.GetLocomotion(Fight.Params), ELocomotion::Attack1);
	TestEqual(TEXT("No lunge once the blade has finished"), Fight.Motion.GetVelocity().Size(), 0.0, 1e-6);
	// Half of 250 cm/s over 0.22 s: about 27 cm (a little more, the lunge is sampled every step).
	TestTrue(TEXT("The lunge moved the character about 30 cm"), Fight.Position.X > 22.0 && Fight.Position.X < 40.0);

	Fight.Steps(30);
	TestEqual(TEXT("Back to idle after the swing and its recovery"), Fight.Motion.GetLocomotion(Fight.Params), ELocomotion::Idle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerAttackWalkTest, "CenizaYLuz.Logic.PlayerCombat.SlowedAndFacingKept", CENIZA_LOGIC_TEST_FLAGS)
bool FPlayerAttackWalkTest::RunTest(const FString& Parameters)
{
	FFight Fight;
	// Run to the right of the camera (+Y), then swing while still pushing.
	Fight.Steps(40, FVector2D(1.0, 0.0));
	const double RunSpeed = Fight.Motion.GetVelocity().Size();
	TestTrue(TEXT("Running at full speed"), RunSpeed > 590.0);
	const double RunYaw = Fight.Motion.GetYaw();

	Fight.Step(true, false, FVector2D(1.0, 0.0));
	TestEqual(TEXT("The swing faces where the player pushes"), Fight.Motion.GetYaw(), RunYaw, 1e-6);

	Fight.Steps(18, FVector2D(0.0, 1.0));
	TestEqual(TEXT("A push the other way does not turn the character during the swing"), Fight.Motion.GetYaw(), RunYaw, 1e-6);
	// After the lunge the walk is capped at a quarter of the run speed.
	TestTrue(TEXT("Slow during the swing"), Fight.Motion.GetVelocity().Size() <= 0.25 * 600.0 + 1e-6);

	// A new swing from standing turns toward the push.
	FFight Turn;
	Turn.Step(true, false, FVector2D(0.0, 1.0));
	TestEqual(TEXT("Pushing forward with the camera at yaw 0 faces +X"), Turn.Motion.GetYaw(), 0.0, 1e-6);
	FFight Right;
	Right.Step(true, false, FVector2D(1.0, 0.0));
	TestEqual(TEXT("Pushing right faces +Y"), Right.Motion.GetYaw(), UE_DOUBLE_HALF_PI, 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerDodgeCancelTest, "CenizaYLuz.Logic.PlayerCombat.DodgeCancelsSwing", CENIZA_LOGIC_TEST_FLAGS)
bool FPlayerDodgeCancelTest::RunTest(const FString& Parameters)
{
	// Without a dodge buffer a roll pressed while the blade is still on its way is lost.
	FFight Lost;
	Lost.Step(true);
	Lost.Steps(3);
	Lost.Step(false, true);
	TestEqual(TEXT("No roll while the blade is on its way"), Lost.Count(ELogicEventType::DodgeStarted), 0);
	TestEqual(TEXT("The swing goes on"), Lost.Motion.GetLocomotion(Lost.Params), ELocomotion::Attack1);

	// After the blade has finished a roll cancels the swing.
	FFight Cancel;
	Cancel.Step(true);
	Cancel.Steps(20);
	Cancel.Step(false, true);
	TestEqual(TEXT("The roll started"), Cancel.Count(ELogicEventType::DodgeStarted), 1);
	TestEqual(TEXT("It plays the roll"), Cancel.Motion.GetLocomotion(Cancel.Params), ELocomotion::Dodge);
	TestEqual(TEXT("The combo is over"), Cancel.Motion.GetCombo().GetPhase(), EComboPhase::Idle);
	Cancel.Steps(40);
	TestEqual(TEXT("The cancelled swing does not return"), Cancel.Motion.GetCombo().GetSwingId(), 1);

	// With a dodge buffer a press shortly before the blade finishes waits for it.
	FFight Buffered;
	Buffered.Params.DodgeInputBuffer = 0.15;
	Buffered.Step(true);
	Buffered.Steps(8);
	Buffered.Step(false, true);
	TestEqual(TEXT("Not yet: the blade is still out"), Buffered.Count(ELogicEventType::DodgeStarted), 0);
	Buffered.Steps(6);
	TestEqual(TEXT("The buffered press became a roll once the blade was done"), Buffered.Count(ELogicEventType::DodgeStarted), 1);

	// A press older than the buffer is forgotten.
	FFight Stale;
	Stale.Params.DodgeInputBuffer = 0.15;
	Stale.Step(true);
	Stale.Step(false, true);
	Stale.Steps(30);
	TestEqual(TEXT("A press that waited longer than the buffer is lost"), Stale.Count(ELogicEventType::DodgeStarted), 0);

	// The buffer also holds a press made while the roll is still on cooldown.
	FFight Cooldown;
	Cooldown.Params.DodgeInputBuffer = 0.15;
	Cooldown.Step(false, true);
	Cooldown.Steps(25);
	// The roll lasted 0.42 s and its cooldown is 0.3 s: ready at about 0.72 s. A press 0.1 s before is kept.
	Cooldown.Steps(10);
	Cooldown.Step(false, true);
	Cooldown.Steps(10);
	TestEqual(TEXT("The second roll started thanks to the buffer"), Cooldown.Count(ELogicEventType::DodgeStarted), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerRollBlocksSwingTest, "CenizaYLuz.Logic.PlayerCombat.NoSwingWhileRolling", CENIZA_LOGIC_TEST_FLAGS)
bool FPlayerRollBlocksSwingTest::RunTest(const FString& Parameters)
{
	FFight Fight;
	Fight.Step(false, true);
	Fight.Steps(3);
	Fight.Step(true);
	TestEqual(TEXT("No swing starts in the middle of a roll"), Fight.Motion.GetCombo().GetSwingId(), 0);
	Fight.Steps(30);
	TestEqual(TEXT("The press expired during the roll"), Fight.Motion.GetCombo().GetSwingId(), 0);

	// A press near the end of the roll is kept and the swing starts when the roll is over.
	FFight Late;
	Late.Step(false, true);
	Late.Steps(21);
	Late.Step(true);
	Late.Steps(6);
	TestEqual(TEXT("The swing starts right after the roll"), Late.Motion.GetCombo().GetSwingId(), 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
