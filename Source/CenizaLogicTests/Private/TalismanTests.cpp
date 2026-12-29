#include "CenizaBag.h"
#include "CenizaTalisman.h"
#include "CenizaZone.h"

#include "CenizaGuardianTestFight.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaWorldTest;

namespace
{
	/** A game that owns every talisman and wears none. */
	FProgress Owning(const FGameCatalog& Catalog)
	{
		FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
		for (const FItemDef& Item : Catalog.Items)
		{
			if (Item.Type == EItemType::Special)
			{
				Progress.Inventory.Set(Item, 1);
			}
		}
		return Progress;
	}

	FProgress Wearing(const FGameCatalog& Catalog, FName Talisman)
	{
		FProgress Progress = Owning(Catalog);
		EquipTalisman(Progress, Catalog, Talisman);
		return Progress;
	}
} // namespace

CENIZA_WORLD_TEST(FTalismanEquipTest, "CenizaYLuz.Logic.Talisman.TwoSlotsAndOnlyOwnedOnes")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TestTrue(TEXT("Not had"), EquipTalisman(Progress, Catalog, ItemIds::Talisman) == ETalismanResult::NotOwned);
	Progress = Owning(Catalog);
	TestTrue(TEXT("First"), EquipTalisman(Progress, Catalog, ItemIds::Talisman) == ETalismanResult::Ok);
	TestTrue(TEXT("Not twice"), EquipTalisman(Progress, Catalog, ItemIds::Talisman) == ETalismanResult::AlreadyEquipped);
	TestTrue(TEXT("Second"), EquipTalisman(Progress, Catalog, ItemIds::EchoSeal) == ETalismanResult::Ok);
	TestTrue(TEXT("No third"), EquipTalisman(Progress, Catalog, ItemIds::FirmStone) == ETalismanResult::SlotsFull);
	TestEqual(TEXT("Still two"), Progress.Talismans.Num(), 2);
	TestTrue(TEXT("A potion is not one"), EquipTalisman(Progress, Catalog, TEXT("Potion")) == ETalismanResult::Unknown);
	TestTrue(TEXT("Nor what does not exist"), EquipTalisman(Progress, Catalog, TEXT("Cheat")) == ETalismanResult::Unknown);
	return true;
}

CENIZA_WORLD_TEST(FTalismanReplaceTest, "CenizaYLuz.Logic.Talisman.TakingOffAndReplacing")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Owning(Catalog);
	EquipTalisman(Progress, Catalog, ItemIds::Talisman);
	EquipTalisman(Progress, Catalog, ItemIds::EchoSeal);
	TestTrue(TEXT("Replaced"), ReplaceTalisman(Progress, Catalog, ItemIds::Talisman, ItemIds::FirmStone) == ETalismanResult::Ok);
	TestTrue(TEXT("In the same slot"), Progress.Talismans[0] == ItemIds::FirmStone && Progress.Talismans[1] == ItemIds::EchoSeal);
	TestTrue(TEXT("Not by the other one worn"),
		ReplaceTalisman(Progress, Catalog, ItemIds::FirmStone, ItemIds::EchoSeal) == ETalismanResult::AlreadyEquipped);
	TestTrue(TEXT("Nor one that is not worn"),
		ReplaceTalisman(Progress, Catalog, ItemIds::Talisman, ItemIds::BreakShard) == ETalismanResult::NotEquipped);
	TestTrue(TEXT("Off"), UnequipTalisman(Progress, ItemIds::FirmStone) == ETalismanResult::Ok);
	TestTrue(TEXT("The other moves up"), Progress.Talismans.Num() == 1 && Progress.Talismans[0] == ItemIds::EchoSeal);
	TestTrue(TEXT("Already off"), UnequipTalisman(Progress, ItemIds::FirmStone) == ETalismanResult::NotEquipped);
	TestEqual(TEXT("Still owned"), Progress.Inventory.Count(ItemIds::FirmStone), 1);
	return true;
}

CENIZA_WORLD_TEST(FTalismanOwnedOnlyTest, "CenizaYLuz.Logic.Talisman.OwnedButNotWornDoesNothing")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FProgress Progress = Owning(Catalog);
	const FCombatKitParams Kit = CombatKitFor(Progress, Catalog);
	TestEqual(TEXT("Roll"), DodgeCooldownFactor(Progress, Catalog), 1.0);
	TestTrue(TEXT("Charges"), Kit.Charges.Max == 3 && Kit.Charges.HitsPerCharge == 3);
	TestEqual(TEXT("Counter"), Kit.Counter.DamageFactor, 1.75);
	TestEqual(TEXT("Potion"), PotionGuardTimeFor(Progress, Catalog), 0.0);
	TestEqual(TEXT("Armour"), BreakBonusFor(Progress, Catalog).ArmorDown, 0.0);
	double Carry = 0.0;
	TestEqual(TEXT("Sparks"), ScaleSparkDrop(Progress, Catalog, 20, Carry), 20);
	TArray<FName> Owned;
	ListOwnedTalismans(Progress, Catalog, Owned);
	TestEqual(TEXT("The six"), Owned.Num(), 6);
	return true;
}

CENIZA_WORLD_TEST(FTalismanKitNumbersTest, "CenizaYLuz.Logic.Talisman.AmuletAndSealChangeTheKit")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FCombatKitParams Amulet = CombatKitFor(Wearing(Catalog, ItemIds::SparkAmulet), Catalog);
	TestEqual(TEXT("Four charges"), Amulet.Charges.Max, 4);
	TestEqual(TEXT("One every two blows"), Amulet.Charges.HitsPerCharge, 2);
	TestEqual(TEXT("Same counter"), Amulet.Counter.DamageFactor, 1.75);
	const FCombatKitParams Seal = CombatKitFor(Wearing(Catalog, ItemIds::EchoSeal), Catalog);
	TestEqual(TEXT("Stronger counter"), Seal.Counter.DamageFactor, 2.25);
	TestEqual(TEXT("Same charges"), Seal.Charges.Max, 3);
	return true;
}

CENIZA_WORLD_TEST(FTalismanNoFreeChargesTest, "CenizaYLuz.Logic.Talisman.PuttingItOnInAFightGivesNoCharge")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Owning(Catalog);
	FCombatKit Kit;
	Kit.SetParams(CombatKitFor(Progress, Catalog));
	Kit.Reset();
	const FCombatFacts Fighting{true, false, false};
	Kit.Advance(CenizaAbilityTest::TestDt, Fighting);
	Kit.GetMutableCharges().SpendForShot();
	Kit.GetMutableCharges().SpendForShot();
	for (int32 Round = 0; Round < 3; ++Round)
	{
		EquipTalisman(Progress, Catalog, ItemIds::SparkAmulet);
		Kit.SetParams(CombatKitFor(Progress, Catalog));
		TestTrue(TEXT("Four to hold, one held"), Kit.GetCharges().GetMax() == 4 && Kit.GetCharges().Get() == 1);
		UnequipTalisman(Progress, ItemIds::SparkAmulet);
		Kit.SetParams(CombatKitFor(Progress, Catalog));
		TestEqual(TEXT("Still one"), Kit.GetCharges().Get(), 1);
	}
	return true;
}

CENIZA_WORLD_TEST(FTalismanBlowCountTest, "CenizaYLuz.Logic.Talisman.ApplyingTheSameNumbersKeepsTheBlowCount")
{
	const FGameCatalog Catalog = MakeCatalog();
	FCombatKit Kit;
	Kit.SetParams(Catalog.Kit);
	Kit.Reset();
	Kit.Advance(CenizaAbilityTest::TestDt, {true, false, false});
	Kit.GetMutableCharges().SpendForShot();
	Kit.NotifyBladeHit(1);
	Kit.NotifyBladeHit(2);
	// A chest or a purchase applies the gear again.
	Kit.SetParams(Catalog.Kit);
	TestEqual(TEXT("Two blows counted"), Kit.GetCharges().GetHits(), 2);
	Kit.SetParams(CombatKitFor(Wearing(Catalog, ItemIds::SparkAmulet), Catalog));
	TestEqual(TEXT("A new pace starts over"), Kit.GetCharges().GetHits(), 0);
	TestEqual(TEXT("Nothing given"), Kit.GetCharges().Get(), 2);
	Kit.NotifyBladeHit(3);
	Kit.NotifyBladeHit(4);
	TestEqual(TEXT("One back after two blows"), Kit.GetCharges().Get(), 3);
	return true;
}

CENIZA_WORLD_TEST(FTalismanPotionGuardTest, "CenizaYLuz.Logic.Talisman.FirmStoneProtectsAfterAPotion")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = Wearing(Catalog, ItemIds::FirmStone);
	Progress.Inventory.Set(*Catalog.FindItem(TEXT("Potion")), 2);
	FPlayerHealth Health;
	Health.Restore(Catalog.Health, 4, 4);
	TArray<FLogicEvent> Events;
	TestTrue(TEXT("Drunk"), UsePotion(Progress, Catalog, Health, 0, Events));
	TestTrue(TEXT("Protected"), Health.IsGuarded() && Health.IsInvulnerable(false));
	FPlayerBlow Blow;
	Blow.Quarters = 4.0;
	TestEqual(TEXT("Nothing hurts"), Health.TakeBlow(Blow, FHurtContext(), Catalog.Health, 1, Events), 0);
	// The time only runs in the steps of the game: 1.5 s are 90 of them.
	for (int32 Step = 0; Step < 89; ++Step)
	{
		Health.Advance(CenizaAbilityTest::TestDt);
	}
	TestTrue(TEXT("To the last step"), Health.IsGuarded());
	Health.Advance(CenizaAbilityTest::TestDt);
	TestFalse(TEXT("Over"), Health.IsGuarded());
	TestEqual(TEXT("Hurts again"), Health.TakeBlow(Blow, FHurtContext(), Catalog.Health, 2, Events), 4);
	return true;
}

CENIZA_WORLD_TEST(FTalismanNoGuardTest, "CenizaYLuz.Logic.Talisman.NoProtectionWithoutTheStoneOrThePotion")
{
	const FGameCatalog Catalog = MakeCatalog();
	TArray<FLogicEvent> Events;
	FProgress Bare = Owning(Catalog);
	Bare.Inventory.Set(*Catalog.FindItem(TEXT("Potion")), 1);
	FPlayerHealth Health;
	Health.Restore(Catalog.Health, 4, 4);
	TestTrue(TEXT("Drunk"), UsePotion(Bare, Catalog, Health, 0, Events));
	TestFalse(TEXT("Owned is not worn"), Health.IsGuarded());
	FProgress Worn = Wearing(Catalog, ItemIds::FirmStone);
	Worn.Inventory.Set(*Catalog.FindItem(TEXT("Potion")), 1);
	Health.Restore(Catalog.Health, 4, 16);
	TestFalse(TEXT("Full life: not drunk"), UsePotion(Worn, Catalog, Health, 0, Events));
	TestFalse(TEXT("So no protection"), Health.IsGuarded());
	Health.Guard(1.0);
	Health.Revive();
	TestFalse(TEXT("Gone on getting up"), Health.IsGuarded());
	return true;
}

CENIZA_WORLD_TEST(FTalismanSparksTest, "CenizaYLuz.Logic.Talisman.PendantGivesItsShareEvenInSmallDrops")
{
	const FGameCatalog Catalog = MakeCatalog();
	const FProgress Progress = Wearing(Catalog, ItemIds::SeekerPendant);
	double Carry = 0.0;
	int32 Total = 0;
	for (int32 Drop = 0; Drop < 20; ++Drop)
	{
		Total += ScaleSparkDrop(Progress, Catalog, 1, Carry);
	}
	TestEqual(TEXT("35 % more of twenty ones"), Total, 27);
	Carry = 0.0;
	TestEqual(TEXT("And of one of forty"), ScaleSparkDrop(Progress, Catalog, 40, Carry), 54);
	TestEqual(TEXT("Nothing from nothing"), ScaleSparkDrop(Progress, Catalog, 0, Carry), 0);
	return true;
}

CENIZA_WORLD_TEST(FTalismanShardTest, "CenizaYLuz.Logic.Talisman.BreakShardLengthensTheBreak")
{
	using namespace CenizaAbilityTest;
	const FGameCatalog Catalog = MakeAbilityCatalog();
	const FGuardianBreakBonus Bonus = BreakBonusFor(Wearing(Catalog, ItemIds::BreakShard), Catalog);
	TestTrue(TEXT("Three and one"), Bonus.ArmorDown == 3.0 && Bonus.Stagger == 1.0);
	FFight Fight;
	if (!TestTrue(TEXT("Second stage"), Fight.ToSecondStage()))
	{
		return false;
	}
	const FVector2D At = Fight.Boss.GetPosition();
	TestTrue(TEXT("Broken"),
		Fight.Boss.NotifyDash(At + FVector2D(-300.0, 150.0), At + FVector2D(300.0, 150.0), Fight.Step, Fight.Events, Bonus));
	const FGuardianParams& Params = Fight.Boss.GetParams();
	TestEqual(TEXT("Longer without armour"), Fight.Boss.GetArmorDownLeft(), Params.ArmorDownTime + 3.0, 1.0e-6);
	TestEqual(TEXT("Longer stagger"), Fight.Boss.GetStaggerTime(), Params.Stagger + 1.0, 1.0e-6);
	Fight.Run(Params.Stagger + 0.5);
	TestTrue(TEXT("Still staggered past the usual"), Fight.Boss.GetPhase() == EGuardianPhase::Stagger);
	Fight.Run(1.0);
	TestTrue(TEXT("Up again"), Fight.Boss.GetPhase() != EGuardianPhase::Stagger);
	return true;
}

CENIZA_WORLD_TEST(FTalismanNoShardTest, "CenizaYLuz.Logic.Talisman.WithoutTheShardTheBreakIsTheUsual")
{
	using namespace CenizaAbilityTest;
	FFight Fight;
	if (!TestTrue(TEXT("Second stage"), Fight.ToSecondStage()))
	{
		return false;
	}
	TestTrue(TEXT("Broken"), Fight.BreakArmor());
	TestEqual(TEXT("Armour"), Fight.Boss.GetArmorDownLeft(), Fight.Boss.GetParams().ArmorDownTime, 1.0e-6);
	TestEqual(TEXT("Stagger"), Fight.Boss.GetStaggerTime(), Fight.Boss.GetParams().Stagger, 1.0e-6);
	return true;
}

CENIZA_WORLD_TEST(FTalismanChestTest, "CenizaYLuz.Logic.Talisman.AChestNamesTheTalisman")
{
	FGameCatalog Catalog = MakeCatalog();
	for (FItemDef& Item : Catalog.Items)
	{
		if (Item.Id == ItemIds::SeekerPendant)
		{
			Item.NameKey = TEXT("Item.SeekerPendant.Name");
		}
	}
	Catalog.Chests.Add({TEXT("C.Pendant"), TEXT("Woods"), ItemIds::SeekerPendant, 1});
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	const FGrantResult Grant = OpenChest(Progress, Catalog, TEXT("C.Pendant"));
	const FZoneMessage Message = DescribeChest(Grant, Progress, Catalog);
	TestTrue(TEXT("Its text"), Message.Key == FName(TEXT("World.Chest.Talisman")) && Message.Numbers.IsEmpty());
	TestTrue(TEXT("With its name"), Message.Name == FName(TEXT("Item.SeekerPendant.Name")));
	TestEqual(TEXT("Had"), Progress.Inventory.Count(ItemIds::SeekerPendant), 1);
	TestTrue(TEXT("Not worn by itself"), Progress.Talismans.IsEmpty());
	return true;
}

CENIZA_WORLD_TEST(FTalismanFirstBeaconTest, "CenizaYLuz.Logic.Talisman.OnlyTheFirstBeaconExplainsItself")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	TestTrue(TEXT("The first"), RestAtBeacon(Progress, Catalog, TEXT("B.Plaza"), 8).bFirstBeacon);
	TestFalse(TEXT("The same again"), RestAtBeacon(Progress, Catalog, TEXT("B.Plaza"), 8).bFirstBeacon);
	TestFalse(TEXT("Another one"), RestAtBeacon(Progress, Catalog, TEXT("B.Clearing"), 8).bFirstBeacon);
	return true;
}

CENIZA_WORLD_TEST(FTalismanBagTest, "CenizaYLuz.Logic.Talisman.TheBagShowsTheOwnedOnesAndMarksTheWorn")
{
	const FGameCatalog Catalog = MakeCatalog();
	TArray<FBagCell> Cells;
	ListBag(Wearing(Catalog, ItemIds::FirmStone), Catalog, EBagTab::Gear, Cells);
	TestEqual(TEXT("Six talismans"), Cells.Num(), 6);
	int32 Worn = 0;
	for (const FBagCell& Cell : Cells)
	{
		TestTrue(TEXT("Talisman cell"), Cell.Kind == EBagKind::Talisman);
		Worn += Cell.bEquipped ? 1 : 0;
		TestTrue(TEXT("Only the worn one is marked"), Cell.bEquipped == (Cell.Item == ItemIds::FirmStone));
	}
	TestEqual(TEXT("One"), Worn, 1);
	return true;
}

CENIZA_WORLD_TEST(FTalismanRulesRangeTest, "CenizaYLuz.Logic.Talisman.NumbersOutOfRangeAreReported")
{
	TArray<FString> Before;
	ValidateCatalog(MakeCatalog(), Before);
	const auto Reports = [&Before](const FGameCatalog& Catalog)
	{
		TArray<FString> Errors;
		ValidateCatalog(Catalog, Errors);
		return Errors.Num() > Before.Num();
	};
	FGameCatalog Catalog = MakeCatalog();
	Catalog.Talismans.Slots = 3;
	TestTrue(TEXT("Three slots"), Reports(Catalog));
	Catalog = MakeCatalog();
	Catalog.Talismans.SparkFactor = std::numeric_limits<double>::quiet_NaN();
	TestTrue(TEXT("Not a number"), Reports(Catalog));
	Catalog = MakeCatalog();
	Catalog.Talismans.ChargeBonus = 4;
	TestTrue(TEXT("Too many charges"), Reports(Catalog));
	Catalog = MakeCatalog();
	for (FItemDef& Item : Catalog.Items)
	{
		if (Item.Id == ItemIds::EchoSeal)
		{
			Item.MaxCount = 2;
		}
	}
	TestTrue(TEXT("A talisman is only one"), Reports(Catalog));
	Catalog = MakeCatalog();
	for (FItemDef& Item : Catalog.Items)
	{
		Item.bSellable |= Item.Id == ItemIds::EchoSeal;
	}
	TestTrue(TEXT("Nor sold"), Reports(Catalog));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
