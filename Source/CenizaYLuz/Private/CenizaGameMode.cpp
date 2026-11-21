#include "CenizaGameMode.h"

#include "CenizaArenaSubsystem.h"
#include "CenizaBalanceReader.h"
#include "CenizaDummy.h"
#include "CenizaEnemyAssets.h"
#include "CenizaEnemyData.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaPlayerController.h"
#include "CenizaSessionSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaGameMode, Log, All);

ACenizaGameMode::ACenizaGameMode()
{
	DefaultPawnClass = ACenizaPlayerCharacter::StaticClass();
	PlayerControllerClass = ACenizaPlayerController::StaticClass();
}

void ACenizaGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// With the character chosen on the command line (development builds) there is no choice to wait for.
	if (const UGameInstance* Instance = GetGameInstance())
	{
		if (const UCenizaSessionSubsystem* Session = Instance->GetSubsystem<UCenizaSessionSubsystem>())
		{
			bSessionActive = Session->WasCharacterForced() || Session->GetEntry() == ECenizaEntry::Arena;
		}
	}
}

bool ACenizaGameMode::PlayerCanRestart_Implementation(APlayerController* Player)
{
	return bSessionActive && Super::PlayerCanRestart_Implementation(Player);
}

void ACenizaGameMode::RestartPlayer(AController* NewPlayer)
{
	Super::RestartPlayer(NewPlayer);
	if (NewPlayer && NewPlayer->GetPawn() && bSessionActive)
	{
		if (IsArenaMap())
		{
			StartArena(*NewPlayer->GetPawn());
		}
		else
		{
			PlaceDummy(*NewPlayer->GetPawn());
		}
	}
}

bool ACenizaGameMode::IsArenaMap() const
{
	// The map name carries a prefix when the editor plays in a window (UEDPIE_0_L_Arena).
	return GetWorld() && GetWorld()->GetMapName().EndsWith(CenizaEnemyAssets::ArenaMapName);
}

void ACenizaGameMode::StartArena(APawn& Hero)
{
	if (UCenizaArenaSubsystem* Arena = GetWorld()->GetSubsystem<UCenizaArenaSubsystem>())
	{
		Arena->StartArena(&Hero);
	}
}

void ACenizaGameMode::BeginSession(APlayerController* Player)
{
	if (!Player || bSessionActive)
	{
		return;
	}
	bSessionActive = true;
	RestartPlayer(Player);
}

void ACenizaGameMode::EndSession(APlayerController* Player)
{
	bSessionActive = false;
	RemoveDummy();
	if (UWorld* World = GetWorld())
	{
		if (UCenizaArenaSubsystem* Arena = World->GetSubsystem<UCenizaArenaSubsystem>())
		{
			Arena->StopArena();
		}
	}
	if (Player)
	{
		if (APawn* Hero = Player->GetPawn())
		{
			Player->UnPossess();
			Hero->Destroy();
		}
		// The view goes back to the controller itself: the screens cover it.
		Player->SetViewTarget(Player);
	}
}

void ACenizaGameMode::PlaceDummy(const APawn& Hero)
{
	RemoveDummy();

	// How far ahead of the character it stands comes from the data (Dummy.StartDistance).
	double Distance = 0.0;
	if (!CenizaEnemyData::LoadDummyStartDistance(CenizaBalance::LoadBalanceTable(), Distance))
	{
		UE_LOG(LogCenizaGameMode, Error, TEXT("Dummy.StartDistance could not be read from DT_Balance: the practice dummy is not placed."));
		return;
	}

	// On the ground, in front of the character, facing it.
	const FVector Forward = FVector(Hero.GetActorForwardVector().X, Hero.GetActorForwardVector().Y, 0.0f).GetSafeNormal();
	float FeetHeight = Hero.GetActorLocation().Z;
	if (const UCapsuleComponent* Capsule = Hero.FindComponentByClass<UCapsuleComponent>())
	{
		FeetHeight -= Capsule->GetScaledCapsuleHalfHeight();
	}
	const FVector Where = Hero.GetActorLocation() + Forward * static_cast<float>(Distance);
	const FTransform Place(FRotationMatrix::MakeFromX(-Forward).Rotator(), FVector(Where.X, Where.Y, FeetHeight));

	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Dummy = GetWorld()->SpawnActor<ACenizaDummy>(ACenizaDummy::StaticClass(), Place, Parameters);
}

void ACenizaGameMode::RemoveDummy()
{
	if (ACenizaDummy* Existing = Dummy.Get())
	{
		Existing->Destroy();
	}
	Dummy.Reset();
}
