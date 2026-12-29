// Development console commands: they do not exist in Shipping builds.
#include "CenizaArenaSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaPlayerController.h"
#include "CenizaZoneSubsystem.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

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

	ACenizaPlayerCharacter* FindHero(UWorld* World)
	{
		const ACenizaPlayerController* Controller = FindController(World);
		return Controller ? Cast<ACenizaPlayerCharacter>(Controller->GetPawn()) : nullptr;
	}

	void SetCharges(const TArray<FString>& Args, UWorld* World)
	{
		ACenizaPlayerCharacter* Hero = FindHero(World);
		if (!Hero || Args.Num() != 1 || !Args[0].IsNumeric())
		{
			UE_LOG(LogTemp, Warning, TEXT("Usage: Ceniza.Charges <left> (in a game being played)."));
			return;
		}
		Hero->DebugSetCharges(FCString::Atoi(*Args[0]));
	}

	void WinCounter(UWorld* World)
	{
		if (ACenizaPlayerCharacter* Hero = FindHero(World))
		{
			Hero->DebugWinCounter();
		}
	}

	void LoseGamepad(UWorld* World)
	{
		if (ACenizaPlayerController* Controller = FindController(World))
		{
			Controller->DebugLoseGamepad();
		}
	}

	void SetCamera(const TArray<FString>& Args, UWorld* World)
	{
		ACenizaPlayerController* Controller = FindController(World);
		ACenizaPlayerCharacter* Hero = Controller ? Cast<ACenizaPlayerCharacter>(Controller->GetPawn()) : nullptr;
		if (!Hero || Args.Num() < 2 || Args.Num() > 3 || !Args[0].IsNumeric() || !Args[1].IsNumeric())
		{
			UE_LOG(LogTemp, Warning, TEXT("Usage: Ceniza.Camera <yaw degrees> <pitch degrees> [settle]."));
			return;
		}
		Hero->DebugSetCamera(FCString::Atod(*Args[0]), FCString::Atod(*Args[1]), Args.Num() == 3 && Args[2] == TEXT("settle"));
	}

	void GoTo(const TArray<FString>& Args, UWorld* World)
	{
		UCenizaZoneSubsystem* Zone = World ? World->GetSubsystem<UCenizaZoneSubsystem>() : nullptr;
		if (!Zone || (Args.Num() != 2 && Args.Num() != 4))
		{
			UE_LOG(LogTemp, Warning, TEXT("Usage: Ceniza.Goto <Kind> <Id> [dx dy] (in a zone)."));
			return;
		}
		const FVector2D Offset = Args.Num() == 4 ? FVector2D(FCString::Atod(*Args[2]), FCString::Atod(*Args[3])) : FVector2D(-120.0, 0.0);
		const bool bDone = Zone->DebugGoto(FName(*Args[0]), FName(*Args[1]), Offset);
		UE_LOG(LogTemp, Log, TEXT("Ceniza.Goto %s %s: %s."), *Args[0], *Args[1], bDone ? TEXT("done") : TEXT("not found"));
	}

	void LogState(UWorld* World)
	{
		if (const UCenizaZoneSubsystem* Zone = World ? World->GetSubsystem<UCenizaZoneSubsystem>() : nullptr)
		{
			Zone->DebugLogState();
		}
	}

	UCenizaZoneSubsystem* FindZoneSubsystem(UWorld* World)
	{
		return World ? World->GetSubsystem<UCenizaZoneSubsystem>() : nullptr;
	}

	void Learn(const TArray<FString>& Args, UWorld* World)
	{
		UCenizaZoneSubsystem* Zone = FindZoneSubsystem(World);
		const bool bDone = Zone && Args.Num() == 1 && Zone->DebugLearn(FName(*Args[0]));
		UE_LOG(LogTemp, Log, TEXT("Ceniza.Learn (Pulse|Dash, in a zone): %s."), bDone ? TEXT("done") : TEXT("nothing done"));
	}

	void Give(const TArray<FString>& Args, UWorld* World)
	{
		UCenizaZoneSubsystem* Zone = FindZoneSubsystem(World);
		const bool bDone = Zone && Args.Num() == 2 && Args[1].IsNumeric() && Zone->DebugGive(FName(*Args[0]), FCString::Atoi(*Args[1]));
		UE_LOG(LogTemp, Log, TEXT("Ceniza.Give <Item> <amount> (in a zone): %s."), bDone ? TEXT("done") : TEXT("nothing done"));
	}

	void Solve(const TArray<FString>& Args, UWorld* World)
	{
		UCenizaZoneSubsystem* Zone = FindZoneSubsystem(World);
		const bool bDone = Zone && Args.Num() == 1 && Zone->DebugSolve(FName(*Args[0]));
		UE_LOG(LogTemp, Log, TEXT("Ceniza.Solve <PuzzleId> (of this zone): %s."), bDone ? TEXT("done") : TEXT("nothing done"));
	}

	void GoToZone(const TArray<FString>& Args, UWorld* World)
	{
		UCenizaZoneSubsystem* Zone = FindZoneSubsystem(World);
		const bool bDone =
			Zone && (Args.Num() == 1 || Args.Num() == 2) && Zone->DebugTravel(FName(*Args[0]), Args.Num() == 2 ? FName(*Args[1]) : FName());
		UE_LOG(LogTemp, Log, TEXT("Ceniza.Zone <Zone> [Entry]: %s."), bDone ? TEXT("travelling") : TEXT("nothing done"));
	}

	void Place(const TArray<FString>& Args, UWorld* World)
	{
		UCenizaZoneSubsystem* Zone = FindZoneSubsystem(World);
		bool bValid = Zone && (Args.Num() == 2 || Args.Num() == 3);
		for (int32 Index = 0; bValid && Index < Args.Num(); ++Index)
		{
			bValid = Args[Index].IsNumeric();
		}
		const bool bDone = bValid && Zone->DebugPlace(FVector2D(FCString::Atod(*Args[0]), FCString::Atod(*Args[1])),
										 Args.Num() == 3 ? FCString::Atod(*Args[2]) : 0.0);
		UE_LOG(LogTemp, Log, TEXT("Ceniza.Place <x> <y> [yaw degrees]: %s."), bDone ? TEXT("done") : TEXT("nothing done"));
	}

	/** A screenshot with the interface into %LOCALAPPDATA%\CenizaYLuz-Dev\Captures. The name is a plain file name. */
	void Shot(const TArray<FString>& Args, UWorld* World)
	{
		bool bValid = Args.Num() == 1 && !Args[0].IsEmpty() && Args[0].Len() <= 64;
		for (int32 Index = 0; bValid && Index < Args[0].Len(); ++Index)
		{
			bValid = FChar::IsAlnum(Args[0][Index]) || Args[0][Index] == TEXT('_');
		}
		const FString Base = FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA"));
		if (!bValid || Base.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("Usage: Ceniza.Shot <name> (letters, digits and underscore)."));
			return;
		}
		const FString File = FPaths::Combine(Base, TEXT("CenizaYLuz-Dev"), TEXT("Captures"), Args[0] + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(File, true, false);
		UE_LOG(LogTemp, Log, TEXT("Ceniza.Shot: %s."), *Args[0]);
	}

	FAutoConsoleCommandWithWorldAndArgs GoToCommand(TEXT("Ceniza.Goto"),
		TEXT("Puts the character beside a thing of the zone. Usage: Ceniza.Goto <Kind> <Id> [dx dy]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GoTo));

	FAutoConsoleCommandWithWorldAndArgs CameraCommand(TEXT("Ceniza.Camera"),
		TEXT("Turns the camera. Usage: Ceniza.Camera <yaw degrees> <pitch degrees> [settle]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetCamera));

	FAutoConsoleCommandWithWorldAndArgs LearnCommand(TEXT("Ceniza.Learn"), TEXT("Learns an ability. Usage: Ceniza.Learn <Pulse|Dash>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Learn));

	FAutoConsoleCommandWithWorldAndArgs GiveCommand(TEXT("Ceniza.Give"), TEXT("Puts items in the bag. Usage: Ceniza.Give <Item> <amount>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Give));

	FAutoConsoleCommandWithWorldAndArgs SolveCommand(TEXT("Ceniza.Solve"),
		TEXT("Solves a puzzle of this zone. Usage: Ceniza.Solve <PuzzleId>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Solve));

	FAutoConsoleCommandWithWorldAndArgs ZoneCommand(TEXT("Ceniza.Zone"), TEXT("Goes to a zone. Usage: Ceniza.Zone <Zone> [Entry]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GoToZone));

	FAutoConsoleCommandWithWorldAndArgs PlaceCommand(TEXT("Ceniza.Place"),
		TEXT("Puts the character on a point of the ground. Usage: Ceniza.Place <x> <y> [yaw degrees]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Place));

	FAutoConsoleCommandWithWorld StateCommand(TEXT("Ceniza.State"), TEXT("Writes the progress of the adventure to the log."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&LogState));

	FAutoConsoleCommandWithWorldAndArgs ShotCommand(TEXT("Ceniza.Shot"),
		TEXT("Takes a screenshot with the interface. Usage: Ceniza.Shot <name>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Shot));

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

	FAutoConsoleCommandWithWorldAndArgs ChargesCommand(TEXT("Ceniza.Charges"),
		TEXT("Starts a fight with this many charges of Light left. Usage: Ceniza.Charges <left>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetCharges));

	FAutoConsoleCommandWithWorld CounterCommand(TEXT("Ceniza.Counter"), TEXT("Gives the counter-attack of a perfect dodge."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&WinCounter));

	FAutoConsoleCommandWithWorld GamepadLostCommand(TEXT("Ceniza.GamepadLost"),
		TEXT("Behaves as if the gamepad had just been unplugged while it was the device in use (to see the pause it opens)."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&LoseGamepad));

	FAutoConsoleCommandWithWorld OverlayCommand(TEXT("Ceniza.Overlay"), TEXT("Shows or hides the debug panel (the same as F3)."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&ToggleOverlay));
} // namespace

#endif // !UE_BUILD_SHIPPING
