#include "CenizaFixedStep.h"
#include "CenizaPlayerMotion.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	/** Plays Steps of the player's motion; Ask fills the intent of each step. Returns the step at which each swing starts. */
	TArray<int32> SwingStarts(int32 Steps, TFunctionRef<void(int32, FPlayerIntent&)> Ask, TArray<int32>* OutRolls = nullptr)
	{
		const FPlayerParams Params = CenizaTest::PlayerParams();
		FPlayerMotion Motion;
		Motion.Reset(0.0);
		TArray<FLogicEvent> Events;
		TArray<int32> Starts;
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			FPlayerIntent Intent;
			Ask(Step, Intent);
			Events.Reset();
			Motion.Step(Intent, 0.0, Params, Step, Events);
			for (const FLogicEvent& Event : Events)
			{
				if (Event.Type == ELogicEventType::ComboStepStarted)
				{
					Starts.Add(Step);
				}
				else if (OutRolls && Event.Type == ELogicEventType::DodgeStarted)
				{
					OutRolls->Add(Step);
				}
			}
		}
		return Starts;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeldRhythmTest, "CenizaYLuz.Logic.HeldAttack.SameRhythmAsTapping", CENIZA_LOGIC_TEST_FLAGS)
bool FHeldRhythmTest::RunTest(const FString& Parameters)
{
	const TArray<int32> Tapping = SwingStarts(360, [](int32, FPlayerIntent& Intent) { Intent.bAttack = true; });
	const TArray<int32> Holding = SwingStarts(360,
		[](int32 Step, FPlayerIntent& Intent)
		{
			Intent.bAttack = Step == 0;
			Intent.bAttackHeld = true;
		});
	TestTrue(TEXT("The combo goes round several times"), Holding.Num() > 6);
	TestTrue(TEXT("Swing by swing at the same steps"), Holding == Tapping);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeldReleaseTest, "CenizaYLuz.Logic.HeldAttack.LettingGoStops", CENIZA_LOGIC_TEST_FLAGS)
bool FHeldReleaseTest::RunTest(const FString& Parameters)
{
	// Let go in the middle of the first swing: no second one.
	const TArray<int32> Starts = SwingStarts(240,
		[](int32 Step, FPlayerIntent& Intent)
		{
			Intent.bAttack = Step == 0;
			Intent.bAttackHeld = Step < 4;
		});
	TestEqual(TEXT("One swing"), Starts.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeldCommitmentTest, "CenizaYLuz.Logic.HeldAttack.TheRollCutsItNoSooner", CENIZA_LOGIC_TEST_FLAGS)
bool FHeldCommitmentTest::RunTest(const FString& Parameters)
{
	// A dodge asked for early in a swing, again and again, until it comes out.
	const auto Play = [](bool bHeld)
	{
		TArray<int32> Rolls;
		SwingStarts(
			90,
			[bHeld](int32 Step, FPlayerIntent& Intent)
			{
				Intent.bAttack = Step == 0;
				Intent.bAttackHeld = bHeld;
				Intent.bDodge = Step >= 3;
			},
			&Rolls);
		return Rolls.IsEmpty() ? INDEX_NONE : Rolls[0];
	};
	const int32 Held = Play(true);
	TestTrue(TEXT("Not before the blade is done (0.22 s)"), Held >= 12);
	TestEqual(TEXT("The same step as without holding"), Held, Play(false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeldAfterRollTest, "CenizaYLuz.Logic.HeldAttack.SwingsAgainAfterTheRoll", CENIZA_LOGIC_TEST_FLAGS)
bool FHeldAfterRollTest::RunTest(const FString& Parameters)
{
	TArray<int32> Rolls;
	const TArray<int32> Starts = SwingStarts(
		90,
		[](int32 Step, FPlayerIntent& Intent)
		{
			Intent.bAttack = Step == 0;
			Intent.bAttackHeld = true;
			Intent.bDodge = Step == 20;
		},
		&Rolls);
	if (!TestEqual(TEXT("One roll"), Rolls.Num(), 1))
	{
		return false;
	}
	const int32 RollSteps = FMath::RoundToInt32(CenizaTest::DodgeParams().Duration * FixedStepHz);
	const bool bNoneDuring = !Starts.ContainsByPredicate([&](int32 Step) { return Step >= Rolls[0] && Step < Rolls[0] + RollSteps - 1; });
	TestTrue(TEXT("No swing during the roll"), bNoneDuring);
	TestTrue(TEXT("And another once it ends"), Starts.Last() >= Rolls[0] + RollSteps - 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
