#include "CenizaTestData.h"
#include "CenizaWorldData.h"
#include "CenizaZoneRows.h"
#include "Engine/DataTable.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace CenizaTestData;

namespace
{
	constexpr EAutomationTestFlags LoaderFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	bool HasErrorWith(const TArray<FString>& Errors, const TCHAR* Part)
	{
		return Errors.ContainsByPredicate([Part](const FString& Error) { return Error.Contains(Part); });
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardianDataTest, "CenizaYLuz.Data.World.GuardianDataIsInRange", LoaderFlags)
bool FGuardianDataTest::RunTest(const FString& Parameters)
{
	FString Csv;
	FCenizaWorldTables Tables;
	if (!TestTrue(TEXT("Guardian.json can be read"), GuardianCsv(Csv)) || !TestTrue(TEXT("Tables"), CenizaWorldData::LoadTables(Tables)))
	{
		return false;
	}
	Tables.Guardian = MakeTable(*this, FCenizaGuardianRow::StaticStruct(), Csv);
	Ceniza::FGameCatalog Catalog;
	TArray<FString> Errors;
	CenizaWorldData::BuildCatalog(Tables, Catalog, &Errors);
	TestEqual(TEXT("No errors"), FString::Join(Errors, TEXT("\n")), FString());
	TestTrue(TEXT("The Guardian is in"), Catalog.bHasGuardian);
	TArray<FString> Ranges;
	TestTrue(TEXT("Every number in its range"), Ceniza::ValidateGuardian(Catalog.Guardian, Ranges));
	TestTrue(
		TEXT("The second stage waits less"), Catalog.Guardian.Stage2Stalk > 0.0 && Catalog.Guardian.Stage2Stalk < Catalog.Guardian.Stalk);
	TestTrue(TEXT("Two patterns"), !Catalog.Guardian.Stage1.IsEmpty() && !Catalog.Guardian.Stage2.IsEmpty());
	TestTrue(TEXT("And one for a player far away"), !Catalog.Guardian.Far.IsEmpty());
	TestTrue(TEXT("Three attacks with harm"),
		Catalog.Guardian.Sweep.Damage > 0.0 && Catalog.Guardian.Spikes.Damage > 0.0 && Catalog.Guardian.Shards.Damage > 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FZoneShapeErrorsTest, "CenizaYLuz.Data.World.BadShapeRowsAreReported", LoaderFlags)
bool FZoneShapeErrorsTest::RunTest(const FString& Parameters)
{
	FCenizaWorldTables Tables;
	if (!TestTrue(TEXT("Tables"), CenizaWorldData::LoadTables(Tables)))
	{
		return false;
	}
	// Each of these is wrong in its own way; none may stop the load by crashing.
	Tables.ZoneShapes = MakeTable(*this, FCenizaZoneShapeRow::StaticStruct(),
		TEXT("Name,Zone,Kind,Ref,X,Y,HalfX,HalfY,Height\n") //
		TEXT("a,Lumbre,bounds,,0,0,3000,3000,0\n")			//
		TEXT("nowhere,Nowhere,wall,,0,0,10,10,0\n")			//
		TEXT("kind,Lumbre,moat,,0,0,10,10,0\n")				//
		TEXT("flat,Lumbre,wall,,0,0,0,10,0\n")				//
		TEXT("gate,Lumbre,gate,NoGate,0,0,10,10,0\n")		//
		TEXT("exit,Lumbre,exit,NoExit,0,0,10,10,0\n")		//
		TEXT("chest,Lumbre,chest,NoChest,0,0,0,0,0\n")		//
		TEXT("entry,Lumbre,entry,NoEntry,0,0,0,0,0\n")		//
		TEXT("stone,Lumbre,stone,NoSwitch,0,0,0,0,0\n"));
	AddExpectedError(TEXT("."), EAutomationExpectedErrorFlags::Contains, 0);
	Ceniza::FGameCatalog Catalog;
	TArray<FString> Errors;
	TestFalse(TEXT("Not accepted"), CenizaWorldData::BuildCatalog(Tables, Catalog, &Errors));
	for (const TCHAR* Row : {TEXT("row nowhere"), TEXT("row kind"), TEXT("row flat"), TEXT("row gate"), TEXT("row exit"), TEXT("row chest"),
			 TEXT("row entry"), TEXT("row stone")})
	{
		TestTrue(FString::Printf(TEXT("Reports %s"), Row), HasErrorWith(Errors, Row));
	}
	TestTrue(TEXT("And the arrival points left without a place"), HasErrorWith(Errors, TEXT("has no place")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
