#include "CenizaDataRows.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags RowTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** The importer matches CSV columns to properties by name and type, so a rename or a type change breaks the import. */
	struct FColumn
	{
		const TCHAR* Name;
		FFieldClass* Type;
	};

	void CheckColumns(FAutomationTestBase& Test, const UScriptStruct* Struct, const TArray<FColumn>& Columns)
	{
		int32 PropertyCount = 0;
		for (TFieldIterator<FProperty> It(Struct, EFieldIteratorFlags::ExcludeSuper); It; ++It)
		{
			++PropertyCount;
		}
		Test.TestEqual(*FString::Printf(TEXT("%s: number of columns"), *Struct->GetName()), PropertyCount, Columns.Num());

		for (const FColumn& Column : Columns)
		{
			const FProperty* Property = Struct->FindPropertyByName(Column.Name);
			if (!Test.TestNotNull(*FString::Printf(TEXT("%s: column %s exists"), *Struct->GetName(), Column.Name), Property))
			{
				continue;
			}
			Test.TestTrue(*FString::Printf(TEXT("%s: column %s has the expected type"), *Struct->GetName(), Column.Name),
				Property->GetClass() == Column.Type);
		}
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDataRowColumnsTest, "CenizaYLuz.Data.Rows.Columns", RowTestFlags)
bool FDataRowColumnsTest::RunTest(const FString& Parameters)
{
	CheckColumns(*this, FCenizaBalanceRow::StaticStruct(),
		{{TEXT("Group"), FNameProperty::StaticClass()}, {TEXT("Value"), FFloatProperty::StaticClass()},
			{TEXT("Min"), FFloatProperty::StaticClass()}, {TEXT("Max"), FFloatProperty::StaticClass()},
			{TEXT("Unit"), FNameProperty::StaticClass()}});

	CheckColumns(*this, FCenizaCharacterRow::StaticStruct(),
		{{TEXT("NameKey"), FNameProperty::StaticClass()}, {TEXT("TaglineKey"), FNameProperty::StaticClass()},
			{TEXT("SiblingId"), FNameProperty::StaticClass()}, {TEXT("HairStyle"), FNameProperty::StaticClass()},
			{TEXT("Accessory"), FNameProperty::StaticClass()}, {TEXT("HeightScale"), FFloatProperty::StaticClass()},
			{TEXT("SkinColor"), FStrProperty::StaticClass()}, {TEXT("HairColor"), FStrProperty::StaticClass()},
			{TEXT("EyesColor"), FStrProperty::StaticClass()}, {TEXT("IrisColor"), FStrProperty::StaticClass()},
			{TEXT("OutfitColor"), FStrProperty::StaticClass()}, {TEXT("OutfitDarkColor"), FStrProperty::StaticClass()},
			{TEXT("AccentColor"), FStrProperty::StaticClass()}, {TEXT("ClothColor"), FStrProperty::StaticClass()},
			{TEXT("PantsColor"), FStrProperty::StaticClass()}, {TEXT("BootsColor"), FStrProperty::StaticClass()},
			{TEXT("BladeColor"), FStrProperty::StaticClass()}, {TEXT("HiltColor"), FStrProperty::StaticClass()},
			{TEXT("GuardColor"), FStrProperty::StaticClass()}});

	CheckColumns(*this, FCenizaQualityRow::StaticStruct(),
		{{TEXT("Level"), FIntProperty::StaticClass()}, {TEXT("HardwareScaling"), FFloatProperty::StaticClass()},
			{TEXT("MaxRenderHeight"), FIntProperty::StaticClass()}, {TEXT("ShadowMapSize"), FIntProperty::StaticClass()},
			{TEXT("SoftShadows"), FBoolProperty::StaticClass()}, {TEXT("Bloom"), FBoolProperty::StaticClass()},
			{TEXT("MsaaSamples"), FIntProperty::StaticClass()}, {TEXT("Fxaa"), FBoolProperty::StaticClass()},
			{TEXT("LightShafts"), FBoolProperty::StaticClass()}});
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
