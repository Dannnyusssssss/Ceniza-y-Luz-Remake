#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

/*
 * Every change of level goes through UCenizaTravelSubsystem (the card, the character held, the way back after a failure):
 * a call anywhere else would skip all of it. The sources are read to see that there is none.
 */

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCenizaSingleLevelChangerTest, "CenizaYLuz.Data.Travel.OnlyOneChangesLevel",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCenizaSingleLevelChangerTest::RunTest(const FString& Parameters)
{
	const FString Owner = TEXT("CenizaTravelLoad.cpp");
	// The engine's ways of changing level, spelled in two halves so this file does not find itself.
	const FString Calls[] = {FString(TEXT("OpenLevel")) + TEXT("("), FString(TEXT("OpenLevelBySoftObjectPtr")) + TEXT("("),
		FString(TEXT("ServerTravel")) + TEXT("("), FString(TEXT("ClientTravel")) + TEXT("("), FString(TEXT("SetClientTravel")) + TEXT("("),
		FString(TEXT("->Browse")) + TEXT("(")};

	TArray<FString> Files;
	const FString Root = FPaths::Combine(FPaths::ProjectDir(), TEXT("Source"));
	IFileManager::Get().FindFilesRecursive(Files, *Root, TEXT("*.cpp"), true, false, false);
	IFileManager::Get().FindFilesRecursive(Files, *Root, TEXT("*.h"), true, false, false);
	if (!TestTrue(TEXT("The sources are there to be read"), Files.Num() > 0))
	{
		return false;
	}

	bool bOwnerOpens = false;
	for (const FString& File : Files)
	{
		FString Code;
		if (!TestTrue(FString::Printf(TEXT("Read %s"), *File), FFileHelper::LoadFileToString(Code, *File)))
		{
			continue;
		}
		for (const FString& Call : Calls)
		{
			if (!Code.Contains(Call, ESearchCase::CaseSensitive))
			{
				continue;
			}
			const bool bOwner = FPaths::GetCleanFilename(File) == Owner;
			bOwnerOpens |= bOwner;
			TestTrue(FString::Printf(TEXT("Only %s changes level, not %s"), *Owner, *FPaths::GetCleanFilename(File)), bOwner);
		}
	}
	TestTrue(TEXT("The owner is found changing level (the search works)"), bOwnerOpens);
	return true;
}

#endif
