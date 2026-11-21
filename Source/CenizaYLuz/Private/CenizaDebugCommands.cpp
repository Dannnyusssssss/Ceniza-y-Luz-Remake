// Development console commands: they do not exist in Shipping builds.
#include "CenizaArenaSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaPlayerController.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	ACenizaPlayerController* FindController(UWorld* World)
	{
		return World ? Cast<ACenizaPlayerController>(UGameplayStatics::GetPlayerController(World, 0)) : nullptr;
	}

	void PressKey(const TArray<FString>& Args, UWorld* World)
	{
		ACenizaPlayerController* Controller = FindController(World);
		if (!Controller || Args.Num() != 1)
		{
			UE_LOG(LogTemp, Warning, TEXT("Usage: Ceniza.Key <KeyName> (for example Enter, Down, SpaceBar, J, Escape)."));
			return;
		}
		const FKey Key{FName(*Args[0])};
		if (!Key.IsValid())
		{
			UE_LOG(LogTemp, Warning, TEXT("Ceniza.Key: '%s' is not a key."), *Args[0]);
			return;
		}
		Controller->DebugPressKey(Key);
	}

	void ToggleOverlay(UWorld* World)
	{
		if (ACenizaPlayerController* Controller = FindController(World))
		{
			Controller->ToggleDebugOverlay();
		}
	}

	void DefeatEnemies(UWorld* World)
	{
		if (UCenizaArenaSubsystem* Arena = World ? World->GetSubsystem<UCenizaArenaSubsystem>() : nullptr)
		{
			UE_LOG(LogTemp, Log, TEXT("Ceniza.DefeatEnemies: %d enemies defeated."), Arena->DebugDefeatAll());
		}
	}

	void DefeatPlayer(UWorld* World)
	{
		ACenizaPlayerController* Controller = FindController(World);
		if (ACenizaPlayerCharacter* Hero = Controller ? Cast<ACenizaPlayerCharacter>(Controller->GetPawn()) : nullptr)
		{
			Hero->DebugDefeat();
		}
	}

	FAutoConsoleCommandWithWorldAndArgs KeyCommand(TEXT("Ceniza.Key"),
		TEXT("Presses and releases a key as a player would: menus get it as a key press, the game as player input. Usage: Ceniza.Key "
			 "<KeyName>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PressKey));

	FAutoConsoleCommandWithWorld DefeatCommand(TEXT("Ceniza.DefeatEnemies"),
		TEXT("Defeats every enemy of the arena at once (to see the next wave without fighting)."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&DefeatEnemies));

	FAutoConsoleCommandWithWorld DefeatPlayerCommand(TEXT("Ceniza.DefeatPlayer"),
		TEXT("Takes all the player's hearts at once (to see the defeat and the death screen)."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&DefeatPlayer));

	FAutoConsoleCommandWithWorld OverlayCommand(TEXT("Ceniza.Overlay"), TEXT("Shows or hides the debug panel (the same as F3)."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&ToggleOverlay));
} // namespace

#endif // !UE_BUILD_SHIPPING
