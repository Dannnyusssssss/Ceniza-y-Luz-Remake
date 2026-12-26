#include "CenizaContrast.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContrastRatioTest, "CenizaYLuz.Logic.Contrast.WcagRatio", CENIZA_LOGIC_TEST_FLAGS)

bool FContrastRatioTest::RunTest(const FString& Parameters)
{
	using namespace Ceniza;
	TestEqual(TEXT("Black on white"), ContrastRatio(FLinearColor::White, FLinearColor::Black), 21.0, 1.0e-6);
	TestEqual(TEXT("Either way round"), ContrastRatio(FLinearColor::Black, FLinearColor::White), 21.0, 1.0e-6);
	TestEqual(TEXT("The same colour"), ContrastRatio(FLinearColor::Gray, FLinearColor::Gray), 1.0, 1.0e-6);
	const FLinearColor Half = CompositeOver(FLinearColor(0.0f, 0.0f, 0.0f, 0.5f), FLinearColor::White);
	TestEqual(TEXT("Half a black panel over white"), static_cast<double>(Half.R), 0.5, 1.0e-6);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
