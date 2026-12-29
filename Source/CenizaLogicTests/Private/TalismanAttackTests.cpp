#include "CenizaFixedStep.h"
#include "CenizaPlayerMotion.h"
#include "CenizaTalisman.h"
#include "CenizaZone.h"

#include "CenizaGuardianTestFight.h"
#include "CenizaTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaWorldTest;

/* No talisman is changed in the middle of an attack, and pausing on one never leaves the player stuck with it. */

namespace
{
	/** Longer than the gesture of the Pulse of the tests. */
	constexpr double PulseGesture = 0.4;

	/** Owns every talisman and wears the Embers and the Echo Seal. */
	FProgress Dressed(const FGameCatalog& Catalog)
	{
		FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
		for (const FItemDef& Item : Catalog.Items)
		{
			if (Item.Type == EItemType::Special)
			{
				Progress.Inventory.Set(Item, 1);
			}
		}
		EquipTalisman(Progress, Catalog, ItemIds::Talisman);
		EquipTalisman(Progress, Catalog, ItemIds::EchoSeal);
		return Progress;
	}

	/** One logic step of a player standing still with these buttons. */
	void Step(FPlayerMotion& Motion, const FPlayerIntent& Intent, int64& StepIndex)
	{
		TArray<FLogicEvent> Events;
		Motion.Step(Intent, 0.0, CenizaTest::PlayerParams(), ++StepIndex, Events);
	}

	bool IsPlaying(const FPlayerMotion& Motion)
	{
		return IsAttackPlaying(Motion, 1.0e6, PulseGesture);
	}

	/** Steps with nothing pressed until no attack is being played; -1 if it is still on after five seconds. */
	int32 StepsUntilFree(FPlayerMotion& Motion, int64& StepIndex)
	{
		for (int32 Count = 0; Count < 300; ++Count)
		{
			if (!IsPlaying(Motion))
			{
				return Count;
			}
			Step(Motion, FPlayerIntent(), StepIndex);
		}
		return -1;
	}
} // namespace

CENIZA_WORLD_TEST(FTalismanMidAttackTest, "CenizaYLuz.Logic.Talisman.NoChangeInTheMiddleOfAnAttack")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Dressed(Catalog);
	const TArray<FName> Worn = Progress.Talismans;

	TestTrue(TEXT("Not taken off"), UnequipTalisman(Progress, ItemIds::Talisman, true) == ETalismanResult::MidAttack);
	TestTrue(TEXT("Not replaced"),
		ReplaceTalisman(Progress, Catalog, ItemIds::Talisman, ItemIds::FirmStone, true) == ETalismanResult::MidAttack);
	TestTrue(TEXT("Not put on, and the answer is about the attack, not the full slots"),
		EquipTalisman(Progress, Catalog, ItemIds::FirmStone, true) == ETalismanResult::MidAttack);
	TestTrue(TEXT("Nothing changed"), Progress.Talismans == Worn);

	TestTrue(TEXT("Replaced once it is over"),
		ReplaceTalisman(Progress, Catalog, ItemIds::Talisman, ItemIds::FirmStone, false) == ETalismanResult::Ok);
	TestTrue(TEXT("Taken off"), UnequipTalisman(Progress, ItemIds::FirmStone, false) == ETalismanResult::Ok);
	TestTrue(TEXT("Put on"), EquipTalisman(Progress, Catalog, ItemIds::BreakShard, false) == ETalismanResult::Ok);
	return true;
}

CENIZA_WORLD_TEST(FTalismanPausedSwingTest, "CenizaYLuz.Logic.Talisman.APausedSwingEndsWhenPlayGoesOn")
{
	FPlayerMotion Motion;
	Motion.Reset(0.0);
	int64 StepIndex = 0;
	TestFalse(TEXT("Standing is no attack"), IsPlaying(Motion));

	FPlayerIntent Held;
	Held.bAttack = true;
	Held.bAttackHeld = true;
	for (int32 Index = 0; Index < 40; ++Index)
	{
		Step(Motion, Held, StepIndex);
		Held.bAttack = false;
	}
	// A pause takes no steps: the swing is still the same however long it lasts, and the answer is still no.
	TestTrue(TEXT("Paused on a swing"), IsPlaying(Motion));
	TestTrue(TEXT("And still on it"), IsPlaying(Motion));

	// The pause let go of the button: the swing under way ends on its own, at most the rest of the combo.
	const FComboParams Combo = CenizaTest::ComboParams();
	double Longest = 0.0;
	for (const FComboStepParams& Swing : Combo.Steps)
	{
		Longest += Swing.Duration;
	}
	const int32 Waited = StepsUntilFree(Motion, StepIndex);
	TestTrue(TEXT("It ends"), Waited >= 0);
	TestTrue(TEXT("Soon"), Waited * FixedStepSeconds <= Longest);
	TestTrue(TEXT("It stays ended"), !IsPlaying(Motion));
	return true;
}

CENIZA_WORLD_TEST(FTalismanMashedSwingTest, "CenizaYLuz.Logic.Talisman.PressesKeptBeforeThePauseDoNotChainForEver")
{
	FPlayerMotion Motion;
	Motion.Reset(0.0);
	int64 StepIndex = 0;
	FPlayerIntent Tap;
	Tap.bAttack = true;
	for (int32 Index = 0; Index < 60; ++Index)
	{
		Step(Motion, Tap, StepIndex);
	}
	TestTrue(TEXT("Attacking"), IsPlaying(Motion));
	const int32 Waited = StepsUntilFree(Motion, StepIndex);
	TestTrue(TEXT("Free again within two seconds"), Waited >= 0 && Waited * FixedStepSeconds <= 2.0);
	return true;
}

CENIZA_WORLD_TEST(FTalismanPulseGestureTest, "CenizaYLuz.Logic.Talisman.ThePulseIsAnAttackWhileItsGestureLasts")
{
	FPlayerMotion Motion;
	Motion.Reset(0.0);
	TestTrue(TEXT("Just shot"), IsAttackPlaying(Motion, 0.0, PulseGesture));
	TestTrue(TEXT("Half way"), IsAttackPlaying(Motion, PulseGesture * 0.5, PulseGesture));
	TestFalse(TEXT("Over"), IsAttackPlaying(Motion, PulseGesture, PulseGesture));
	TestFalse(TEXT("No shot"), IsAttackPlaying(Motion, -1.0, PulseGesture));
	TestFalse(TEXT("No gesture to show"), IsAttackPlaying(Motion, 0.0, 0.0));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
