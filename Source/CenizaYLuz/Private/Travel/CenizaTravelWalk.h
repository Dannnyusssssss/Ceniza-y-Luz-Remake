#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

#include "CenizaPlayerCharacter.h"
#include "CenizaPlayerController.h"

class UCenizaAdventureSubsystem;
class UCenizaSettingsSubsystem;
class UCenizaTravelSubsystem;

/* Development only: the automated walk through every kind of journey (Ceniza.Travel.Walk). */
namespace CenizaTravelWalk
{
	/** What is done while a crossing is under way. */
	enum class EDuring : uint8
	{
		Nothing,
		/** Confirm as soon as the card accepts it. */
		Skip,
		/** The pause and inventory keys. */
		Keys,
		/** The window loses the focus. */
		FocusLoss,
	};

	/** A queue of steps run from the core ticker, which goes on across levels and while the game is paused. */
	class FWalk : public TSharedFromThis<FWalk>
	{
	public:
		explicit FWalk(UGameInstance& InInstance) : Instance(&InInstance) {}

		void Start();

		void PlanStart();
		void PlanExits();
		void PlanVariants();
		void PlanFailures();
		void PlanDeathAtExit();
		void PlanMenu();

	private:
		/** A step is polled every frame until it answers true or its time runs out. */
		struct FStep
		{
			TFunction<bool()> Poll;
			double Timeout = 30.0;
			FString What;
		};

		bool Tick(float DeltaTime);
		void Do(TFunction<void()> Action);
		void Wait(const TCHAR* What, TFunction<bool()> Done, double Timeout);
		void Pause(double Seconds);
		void Check(bool bOk, const FString& What);
		void LogTimes(const TCHAR* When);

		/** Asks for a journey and follows it until the control is back in Zone (NAME_None: the arena or the title). */
		void Journey(const FString& What, TFunction<void()> Ask, FName Zone);
		void ToTitle(const FString& What);
		/** Walks into the exit holding the forward key, as a player does. */
		void Cross(const TCHAR* ExitId, const FString& What, bool bVerbose = true, EDuring During = EDuring::Nothing);
		void Fail(const TCHAR* ExitId, int32 Mode, const FString& What);
		void Arrived(const FString& What, FName Zone);

		void PlaceOutside(const TCHAR* ExitId);
		void PlaceTouching(const TCHAR* ExitId);
		void Press(const FKey& Key, bool bDown);
		void SlateKey(const FKey& Key);
		void Defeat();

		UWorld* World() const { return Instance.IsValid() ? Instance->GetWorld() : nullptr; }
		ACenizaPlayerController* Controller() const;
		ACenizaPlayerCharacter* Hero() const;
		UCenizaTravelSubsystem* Travel() const;
		UCenizaAdventureSubsystem* Adventure() const;
		UCenizaSettingsSubsystem* SettingsSubsystem() const;
		FName ZoneNow() const;

		TWeakObjectPtr<UGameInstance> Instance;
		TArray<FStep> Steps;
		int32 Index = 0;
		double StepStarted = 0.0;
		int32 Passed = 0;
		int32 Failed = 0;
		/** Times to the control of the crossings. */
		double Shortest = 0.0;
		double Longest = 0.0;
		int32 Crossings = 0;
		/** Scratch of the crossing under way. */
		FVector WalkFrom = FVector::ZeroVector;
		FVector WalkTo = FVector::ZeroVector;
		bool bActed = false;
		FName SavedZone;
	};
} // namespace CenizaTravelWalk

#endif
