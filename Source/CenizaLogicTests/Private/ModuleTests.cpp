#include "CenizaLogic.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaLogicModuleVersionTest, "CenizaYLuz.Logic.Module.Version",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCenizaLogicModuleVersionTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Logic version is positive"), Ceniza::LogicVersion > 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
