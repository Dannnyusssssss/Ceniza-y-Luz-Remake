#include "CenizaZone.h"

#include "CenizaWorldTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace CenizaWorldTest;

CENIZA_WORLD_TEST(FZoneChestMessagesTest, "CenizaYLuz.Logic.Zone.ChestMessages")
{
	FGameCatalog Catalog = MakeCatalog();
	Catalog.Items[4].NameKey = TEXT("Inventory.KeyName.LlaveClaro");
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	const auto Open = [&Catalog, &Progress](const TCHAR* Chest)
	{
		const FGrantResult Grant = OpenChest(Progress, Catalog, FName(Chest));
		return DescribeChest(Grant, Progress, Catalog);
	};
	FZoneMessage Message = Open(TEXT("C.Sparks"));
	TestTrue(TEXT("Sparks"), Message.Key == TEXT("World.Chest.Sparks") && Message.Numbers[0] == 25);
	Message = Open(TEXT("C.Temple"));
	TestTrue(TEXT("Temple level"), Message.Key == TEXT("World.Chest.Temple") && Message.Numbers[0] == 2);
	Message = Open(TEXT("C.Potion"));
	TestTrue(TEXT("Two potions"), Message.Key == TEXT("World.Chest.PotionMany") && Message.Numbers[0] == 2);
	Message = Open(TEXT("C.Fragment"));
	TestTrue(
		TEXT("Fragment one of four"), Message.Key == TEXT("World.Chest.Fragment") && Message.Numbers[0] == 1 && Message.Numbers[1] == 4);
	Message = Open(TEXT("C.Key"));
	TestTrue(TEXT("The key's own text"), Message.Key == TEXT("World.Chest.Key.LlaveClaro"));
	TestTrue(TEXT("Twice says nothing"), Open(TEXT("C.Key")).Key.IsNone());
	return true;
}

CENIZA_WORLD_TEST(FZoneGateTextsTest, "CenizaYLuz.Logic.Zone.PromptsAndGateTexts")
{
	const FGameCatalog Catalog = MakeCatalog();
	FProgress Progress = NewProgress(Catalog, TEXT("Alba"));
	FInteractable Gate;
	Gate.Kind = EInteractKind::Gate;
	Gate.Id = TEXT("G.Key");
	TestTrue(TEXT("Without the key"), PromptTextFor(Gate, Progress, Catalog) == TEXT("Prompt.Gate"));
	Progress.Inventory.Set(*Catalog.FindItem(TEXT("KeyClaro")), 1);
	TestTrue(TEXT("With the key"), PromptTextFor(Gate, Progress, Catalog) == TEXT("Prompt.GateKey"));
	TestTrue(TEXT("Locked by key"), GateLockedText(*Catalog.FindGate(TEXT("G.Key"))) == TEXT("World.GateLocked.Key"));
	TestTrue(TEXT("Locked by puzzle"), GateLockedText(*Catalog.FindGate(TEXT("G.Seq"))) == TEXT("World.GateLocked.Puzzle"));
	TestTrue(TEXT("Locked by flag"), GateLockedText(*Catalog.FindGate(TEXT("G.Blade"))) == TEXT("World.GateLocked.Flag"));
	TestTrue(TEXT("The merchant sells"), IsVendor(Catalog, TEXT("Oren")));
	TestFalse(TEXT("The elder does not"), IsVendor(Catalog, TEXT("Elder")));
	return true;
}

CENIZA_WORLD_TEST(FZoneGroupRingTest, "CenizaYLuz.Logic.Zone.GroupsStandInARing")
{
	const FVector2D Centre(200.0, -900.0);
	TArray<FVector2D> Places;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		double Yaw = 0.0;
		const FVector2D Place = GroupPosition(Centre, 200.0, Index, 3, Yaw);
		TestTrue(TEXT("On the ring"), FMath::IsNearlyEqual(FVector2D::Distance(Place, Centre), 200.0, 1.0e-6));
		for (const FVector2D& Other : Places)
		{
			TestTrue(TEXT("Apart"), FVector2D::Distance(Place, Other) > 200.0);
		}
		Places.Add(Place);
	}
	return true;
}

CENIZA_WORLD_TEST(FZoneThingsValidationTest, "CenizaYLuz.Logic.Zone.ExitsSignsAndGroupsAreChecked")
{
	FGameCatalog Catalog = MakeCatalog();
	Catalog.Exits = {{TEXT("E.Ok"), TEXT("Village"), TEXT("Woods"), TEXT("FromVillage")}};
	Catalog.Signs = {{TEXT("S.Ok"), TEXT("Village"), TEXT("Sign.Text")}};
	Catalog.EnemyGroups = {{TEXT("G.Ok"), TEXT("Woods"), 100.0, {TEXT("Imp")}}};
	TArray<FString> Errors;
	TestTrue(TEXT("Good data passes"), ValidateCatalog(Catalog, Errors));
	Catalog.Exits.Add({TEXT("E.Bad"), TEXT("Village"), TEXT("Woods"), TEXT("Nowhere")});
	Catalog.Signs.Add({TEXT("S.Bad"), TEXT("Moon"), TEXT("Sign.Text")});
	Catalog.EnemyGroups.Add({TEXT("G.Bad"), TEXT("Woods"), 100.0, {}});
	TestFalse(TEXT("Bad data fails"), ValidateCatalog(Catalog, Errors));
	TestEqual(TEXT("One message each"), Errors.Num(), 3);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
