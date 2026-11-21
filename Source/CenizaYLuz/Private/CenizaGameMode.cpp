#include "CenizaGameMode.h"

#include "CenizaDummy.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaPlayerController.h"
#include "CenizaSessionSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace
{
	/**
	 * How far in front of the character the practice dummy stands, in cm (measured on the ground, along the way the character faces
	 * when it appears). TODO(Hito 1): move to Data/Balance.csv as Dummy.StartDistance (proposed value 350, range 150 - 1000).
	 */
	constexpr float PracticeDummyDistance = 350.0f;
} // namespace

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
			bSessionActive = Session->WasCharacterForced();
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
		PlaceDummy(*NewPlayer->GetPawn());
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

	// On the ground, in front of the character, facing it.
	const FVector Forward = FVector(Hero.GetActorForwardVector().X, Hero.GetActorForwardVector().Y, 0.0f).GetSafeNormal();
	float FeetHeight = Hero.GetActorLocation().Z;
	if (const UCapsuleComponent* Capsule = Hero.FindComponentByClass<UCapsuleComponent>())
	{
		FeetHeight -= Capsule->GetScaledCapsuleHalfHeight();
	}
	const FVector Where = Hero.GetActorLocation() + Forward * PracticeDummyDistance;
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
