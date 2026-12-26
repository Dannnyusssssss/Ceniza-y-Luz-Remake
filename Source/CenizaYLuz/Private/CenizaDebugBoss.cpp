// Development console command of the boss fight: it does not exist in Shipping builds.
#include "CenizaBossSubsystem.h"

#if !UE_BUILD_SHIPPING

#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	void BossCommand(const TArray<FString>& Args, UWorld* World)
	{
		UCenizaBossSubsystem* Boss = World ? World->GetSubsystem<UCenizaBossSubsystem>() : nullptr;
		if (!Boss)
		{
			return;
		}
		if (Args.Num() == 2 && Args[0] == TEXT("damage"))
		{
			const double Points = FCString::Atod(*Args[1]);
			UE_LOG(LogTemp, Log, TEXT("Ceniza.Boss: %.0f damage done."), Boss->DebugDamage(Points));
		}
		Boss->DebugLogState();
	}

	FAutoConsoleCommandWithWorldAndArgs BossConsoleCommand(TEXT("Ceniza.Boss"),
		TEXT("Writes the state of the boss fight to the log. Usage: Ceniza.Boss [damage <points>]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&BossCommand));
} // namespace

#endif // !UE_BUILD_SHIPPING
