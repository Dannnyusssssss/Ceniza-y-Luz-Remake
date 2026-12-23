#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"

#include "CenizaCatalog.h"
#include "CenizaDialogue.h"
#include "CenizaEconomy.h"
#include "CenizaFixedStep.h"
#include "CenizaInteract.h"
#include "CenizaPuzzle.h"
#include "CenizaRng.h"
#include "CenizaSparks.h"
#include "CenizaZone.h"

#include "CenizaZoneSubsystem.generated.h"

class ACenizaPlayerCharacter;
class UCenizaAdventureSubsystem;
class UCenizaArenaSubsystem;

/** What the zone asks the screens to show. */
enum class ECenizaZonePanel : uint8
{
	Dialogue,
	Sign,
	Shop,
};

struct FCenizaZonePanelRequest
{
	ECenizaZonePanel Kind = ECenizaZonePanel::Sign;
	/** Villager or sign. */
	FName Who;
	/** Text of a sign. */
	FName TextKey;
	/** What the villager says. */
	TArray<Ceniza::FSpokenLine> Lines;
	/** The villager is a merchant: the shop comes after the conversation. */
	bool bOpensShop = false;
};

/** The line of the interaction prompt: a text key and, for {0}, another one. Key is NAME_None with nothing in reach. */
struct FCenizaZonePrompt
{
	FName Key;
	FName ArgKey;

	bool operator==(const FCenizaZonePrompt& Other) const { return Key == Other.Key && ArgKey == Other.ArgKey; }
};

/**
 * Gives behaviour to what the map of a zone has placed (L_Lumbre, L_Bosque): people, signs, chests, beacons, the shrine,
 * gates, the two puzzles, the exits, the enemies and the sparks they drop. The actors are found by their tags [id, kind]
 * (see Content/Python/build_zones.py); the rules are CenizaLogic's and the progress is UCenizaAdventureSubsystem's. It
 * holds no rules of its own: it asks, moves the pieces and queues the message.
 *
 * The camera is never moved by anything here, and nothing blinks: chests, gates, blocks and switches only slide (at once
 * with "Reduce motion").
 */
UCLASS()
class CENIZAYLUZ_API UCenizaZoneSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return Phase == EPhase::Waiting || Phase == EPhase::Running; }

	/** The character appeared in a zone map. False if this map is no zone (or the data cannot be read). */
	bool StartZone(ACenizaPlayerCharacter& InHero);

	void StopZone();

	/** True from StartZone until the zone is left. */
	bool IsInZone() const { return Phase != EPhase::Off; }

	/** True once the pieces are in place (a frame or so after StartZone). */
	bool IsReady() const { return Phase == EPhase::Running; }

	const FCenizaZonePrompt& GetPrompt() const { return Prompt; }

	/** The interaction key. True if the screens must show something (filled in Out). */
	bool Interact(FCenizaZonePanelRequest& Out);

	/** After falling: back to the last beacon with full life (the level may change). */
	void RespawnHero();

	int32 GetSparks() const;

	/** Takes the oldest message waiting to be shown. */
	bool PopMessage(Ceniza::FZoneMessage& Out);

	/** The shop of a merchant and what can be done there. */
	void GetOffers(FName Vendor, TArray<Ceniza::FShopOffer>& Out) const;
	Ceniza::EShopStatus BuyEntry(FName Entry);
	bool SellOne(FName Item);

	/** Text key that says what happened ("Inventory.Drunk", "Inventory.FullLife"...). */
	FName DrinkPotion();

#if !UE_BUILD_SHIPPING
	/** Development: puts the character beside a thing of the zone (Kind and id as tagged), offset in cm. */
	bool DebugGoto(FName Kind, FName Id, const FVector2D& Offset);

	/** Development: writes the progress and what is on screen to the log. */
	void DebugLogState() const;
#endif

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	enum class EPhase : uint8
	{
		Off,
		/** Waiting for the character to begin play. */
		Waiting,
		Running,
		/** Changing level. */
		Leaving,
	};

	/** A thing the player can use, beside its Ceniza::FInteractable in Items. */
	struct FPiece
	{
		TWeakObjectPtr<AActor> Actor;
		/** Text for the {0} of its prompt (name of the villager, symbol of the switch). */
		FName PromptArg;
	};

	/** A puzzle of this zone: its state and its movable pieces (indexed like its definition). */
	struct FZonePuzzle
	{
		const Ceniza::FPuzzleDef* Def = nullptr;
		Ceniza::FPuzzleState State;
		TArray<TWeakObjectPtr<AActor>> Blocks;
		TArray<TWeakObjectPtr<AActor>> Switches;
		/** Where each switch stands when it is not pressed. */
		TArray<FVector> SwitchHomes;
		double BlockHeight = 0.0;
	};

	struct FExit
	{
		FName Id;
		FBox2D Area;
		/** Only once the character has been outside it (arriving never leaves again). */
		bool bArmed = false;
	};

	/** A piece sliding or turning to its new place. */
	struct FTween
	{
		TWeakObjectPtr<USceneComponent> Target;
		FVector FromLocation = FVector::ZeroVector;
		FVector ToLocation = FVector::ZeroVector;
		FRotator FromRotation = FRotator::ZeroRotator;
		FRotator ToRotation = FRotator::ZeroRotator;
		double Time = 0.0;
		double Duration = 0.0;
		bool bHideWhenDone = false;
	};

	/** CenizaZoneSetup.cpp. */
	void Setup();
	void CollectActors();
	void AddPiece(AActor& Actor, FName Id, FName Kind);
	void SetupPuzzles();
	void ApplyProgress();
	void PlaceHero();
	void StartEnemies();

	/** CenizaZoneSubsystem.cpp. */
	void UpdatePrompt();
	void Say(FName Key);
	void Say(const Ceniza::FZoneMessage& Message);
	int32 FindPiece(Ceniza::EInteractKind Kind, FName Id) const;
	FZonePuzzle* FindPuzzle(FName Id);
	/** Progress.Quarters into the character, and what it carries. */
	void RefreshHero(bool bRestoreHealth);
	bool IsReduceMotion() const;

	/** CenizaZoneActions.cpp. */
	/** Saves what was just won, opened or traded, where the game would continue anyway. Only a failure is told. */
	void Autosave();
	void UseChest(int32 Index);
	void UseBeacon(FName Id);
	void TakeBlade(int32 Index);
	void UseKeyGate(FName Id);

	/** CenizaZonePuzzles.cpp. */
	void UseSwitch(FName PuzzleId, FName SwitchId);
	void PushBlockPiece(int32 Index);
	void ResetBlocks(FName PuzzleId);
	void Solved(const FZonePuzzle& Puzzle);
	void PlaceBlocks(FZonePuzzle& Puzzle, bool bSlide);
	void PressSwitches(FZonePuzzle& Puzzle, bool bSlide);
	bool IsSliding(const FZonePuzzle& Puzzle) const;

	/** CenizaZoneMotion.cpp. */
	void OpenChestLid(AActor& Chest, bool bSlide);
	void OpenGate(FName Id, bool bSlide);
	void Slide(USceneComponent& Target, const FVector& Location, const FRotator& Rotation, double Duration, bool bHideWhenDone = false);
	void AdvanceTweens(double DeltaSeconds);

	/** CenizaZoneSparks.cpp. */
	void StartSparks();
	void ScatterSparks(int32 EnemyId, int32 Count);
	void AdvanceSparks(double DeltaSeconds);
	void ShowSparks();
	void ClearSparks();

	/** CenizaZoneTravel.cpp. */
	void CheckExits();
	void Travel(FName ToZone, FName ToEntry);
	void OpenZone(FName Zone);
	bool FindEntry(FName Entry, FVector& OutLocation, double& OutYaw) const;

	EPhase Phase = EPhase::Off;
	FName ZoneId;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaAdventureSubsystem> Adventure;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaArenaSubsystem> Enemies;

	/** The pool of the sparks on the ground. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> SparkActors;

	const Ceniza::FGameCatalog* Catalog = nullptr;
	TWeakObjectPtr<ACenizaPlayerCharacter> Hero;

	TArray<Ceniza::FInteractable> Items;
	TArray<FPiece> Pieces;
	TArray<FZonePuzzle> Puzzles;
	TArray<FExit> Exits;
	/** Gate actors by id (also the ones that open by themselves). */
	TMap<FName, TWeakObjectPtr<AActor>> Gates;
	/** Arrival points of the map: location on the point and yaw in degrees. */
	TMap<FName, FTransform> Entries;
	TArray<FTween> Tweens;
	TArray<Ceniza::FZoneMessage> Messages;

	FCenizaZonePrompt Prompt;
	Ceniza::FSparkField Sparks;
	Ceniza::FFixedStepper Stepper;
	Ceniza::FRng Rng;
	FDelegateHandle SparksHandle;
};
