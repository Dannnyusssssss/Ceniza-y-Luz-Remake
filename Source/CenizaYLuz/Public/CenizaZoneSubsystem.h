#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"

#include "CenizaAbilityRunner.h"
#include "CenizaCatalog.h"
#include "CenizaDialogue.h"
#include "CenizaEconomy.h"
#include "CenizaFixedStep.h"
#include "CenizaGroundTrace.h"
#include "CenizaInteract.h"
#include "CenizaProgress.h"
#include "CenizaPuzzle.h"
#include "CenizaRng.h"
#include "CenizaSparks.h"
#include "CenizaZone.h"

#include "CenizaZoneSubsystem.generated.h"

class ACenizaPlayerCharacter;
class UCenizaAbilityEffects;
class UCenizaAdventureSubsystem;
class UCenizaArenaSubsystem;
class UCenizaBossSubsystem;
class UCenizaTravelSubsystem;

namespace Ceniza
{
	struct FExitDef;
}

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
	/** Said as it is, with no "press" in front of it (where an exit leads). */
	bool bPlain = false;

	bool operator==(const FCenizaZonePrompt& Other) const { return Key == Other.Key && ArgKey == Other.ArgKey && bPlain == Other.bPlain; }
};

/**
 * Gives behaviour to what the map of a zone has placed (L_Lumbre, L_Bosque, L_Cienaga, L_Cueva): people, signs, chests,
 * beacons, the shrines, gates, the puzzles, the cracks, the abilities, the exits, the enemies and the sparks they drop. The actors are
 * found by their tags [id, kind] (see Content/Python/build_zones.py); the rules are CenizaLogic's and the progress is
 * UCenizaAdventureSubsystem's. It holds no rules of its own: it asks, moves the pieces and queues the message.
 *
 * The camera is never moved by anything here, and nothing blinks: chests, gates, blocks and switches only slide (at once
 * with "Reduce motion"), and every burst of light of the abilities asks the flash limiter first.
 */
UCLASS()
class CENIZAYLUZ_API UCenizaZoneSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return Phase == EPhase::Waiting || Phase == EPhase::Running || bPractice; }

	/** The character appeared in a zone map. False if this map is no zone (or the data cannot be read). */
	bool StartZone(ACenizaPlayerCharacter& InHero);

	void StopZone();

	/** The practice arena: only the abilities, both learnt, and nothing saved (CenizaZonePractice.cpp). */
	void StartPractice(ACenizaPlayerCharacter& InHero);

	/** Coming back after falling in the arena: no shots and no wait. */
	void ResetPractice();

	/** True from StartZone until the zone is left. */
	bool IsInZone() const { return Phase != EPhase::Off; }

	/** True once the pieces are in place (a frame or so after StartZone). */
	bool IsReady() const { return Phase == EPhase::Running; }

	const FCenizaZonePrompt& GetPrompt() const { return Prompt; }

	/** The interaction key. True if the screens must show something (filled in Out). */
	bool Interact(FCenizaZonePanelRequest& Out);

	/*
	 * The abilities and the cracks, fed by the character's own logic step (CenizaZoneAbilities.cpp).
	 */

	/** One step: what starts, the shots, what they reach and the waits. The character moves its body with the answer. */
	Ceniza::FAbilityStart StepAbilities(const Ceniza::FAbilityIntent& Intent, int64 Step);

	const Ceniza::FAbilityRunner& GetAbilities() const { return Abilities; }

	/** A blow landed: the Dash stops where it is. */
	void InterruptDash();

	/** The velocity a body on foot may take: cracks and deep water are shut. */
	FVector2D FilterWalk(const FVector2D& Position, const FVector2D& Velocity) const;

	/** True if the character is over a crack and must go back to OutReturn; the player is told. No life or item is touched. */
	bool GuardCrack(const FVector2D& Position, FVector2D& OutReturn);

	/** Height of the ground under At, looked for around ReferenceZ; ReferenceZ if there is none. */
	double GroundHeight(const FVector2D& At, double ReferenceZ);

	/** Per frame: the shots, drawn Alpha of a step past the last one. */
	void ShowShots(double Alpha);

	/** Text key of what to do next ("Objective.*"), NAME_None out of a zone. */
	FName GetObjectiveKey() const;

	/** For the HUD. False while the ability is not learnt; else the share of the wait left (1 just used) and the seconds. */
	bool GetAbilityState(FName Ability, double& OutFractionLeft, double& OutSecondsLeft) const;

	/** After falling: back to the last beacon, or else to the way into this zone, with full life (the level may change). */
	void RespawnHero();

	/** A journey that left from here did not arrive: the character stands on the arrival point Place of this zone again. */
	void ReturnHero(const Ceniza::FPlace& Place);

	int32 GetSparks() const;

	/** Takes the oldest message waiting to be shown. */
	bool PopMessage(Ceniza::FZoneMessage& Out);

	/** The shop of a merchant and what can be done there. */
	void GetOffers(FName Vendor, TArray<Ceniza::FShopOffer>& Out) const;
	/** Buys or sells up to Quantity and saves once. Returns how many. */
	int32 BuyEntry(FName Entry, int32 Quantity);
	int32 SellItem(FName Item, int32 Quantity);

	/** Text key that says what happened ("Inventory.Drunk", "Inventory.FullLife"...). */
	FName DrinkPotion();

	/*
	 * The talismans, for the inventory (rules: CenizaTalisman.h). The owned ones are the Talisman cells of ListBag. Nothing
	 * changes unless the result is Ok; each change takes effect at once and is saved. None is made in the middle of an attack.
	 */
	bool IsHeroMidAttack() const;
	Ceniza::ETalismanResult EquipTalisman(FName Item);
	Ceniza::ETalismanResult UnequipTalisman(FName Item);
	/** Item goes into the slot of Worn. */
	Ceniza::ETalismanResult ReplaceTalisman(FName Worn, FName Item);
	/** The worn ones, in slot order. */
	TConstArrayView<FName> GetEquippedTalismans() const;
	int32 GetTalismanSlots() const;

#if !UE_BUILD_SHIPPING
	/** Development: puts the character beside a thing of the zone (Kind and id as tagged), offset in cm. */
	bool DebugGoto(FName Kind, FName Id, const FVector2D& Offset);

	/** Development: writes the progress and what is on screen to the log. */
	void DebugLogState() const;

	/** Development (CenizaZoneDebug.cpp): learns an ability, solves a puzzle of this zone, goes to a zone, moves the hero. */
	bool DebugLearn(FName Ability);
	/** Puts items in the bag, by the rules of a chest. */
	bool DebugGive(FName Item, int32 Amount);
	bool DebugSolve(FName PuzzleId);
	bool DebugTravel(FName ToZone, FName ToEntry);
	bool DebugPlace(const FVector2D& At, double YawDegrees);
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
	/** After a talisman was put on or taken off: into the character and onto disk. */
	Ceniza::ETalismanResult KeepTalismans(Ceniza::ETalismanResult Result);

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

	/** CenizaZoneBoss.cpp: the boss of the zone, if it has one that still stands. */
	void StartBoss();
	void StopBoss();
	void OnBossMessage(FName Key);
	void OnBossKilled();
	void OnBossGone();
	void OnBossSparks(const FVector2D& At, int32 Count);

	/** CenizaZoneAbilities.cpp. */
	void StartAbilities();
	void StopAbilities();
	/** True where the abilities work: a zone in play or the practice arena. */
	bool AbilitiesRun() const { return Phase == EPhase::Running || bPractice; }
	/** What has been learnt: the adventure's, or both in the practice arena. */
	Ceniza::FProgress& AbilityProgress();
	void GatherPulseTargets();
	void ApplyPulseHits(int64 Step);
	/** Stops the shots at what only the engine knows of (rocks, columns, chests) and shows how shots ended. */
	void StopShotsAtObstacles();
	void EndShotVisuals();
	void BreakBarrier(FName Gate);
	double SweepDash(const FVector2D& From, const FVector2D& Direction, double Distance);
	/** A burst of light may be shown now (the flash limiter; never with "Reduce flashing"). */
	bool AuthorizeFlash() const;
	bool IsSwitchDone(const FZonePuzzle& Puzzle, int32 Index) const;
	void UseShrine(int32 Index);

	/** CenizaZoneTravel.cpp. */
	void CheckExits();
	void Travel(const Ceniza::FExitDef& Exit);
	bool IsTravelling() const;
	bool FindEntry(FName Entry, FVector& OutLocation, double& OutYaw) const;

	EPhase Phase = EPhase::Off;
	FName ZoneId;
	bool bPractice = false;
	Ceniza::FProgress PracticeProgress;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaAdventureSubsystem> Adventure;

	/** Owns every change of level. */
	UPROPERTY(Transient)
	TObjectPtr<UCenizaTravelSubsystem> Journeys;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaArenaSubsystem> Enemies;

	/** The pool of the sparks on the ground. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> SparkActors;

	UPROPERTY(Transient)
	TObjectPtr<UCenizaBossSubsystem> Boss;

	/** Gates the defeat of the boss opened: they move once it has faded. */
	TArray<FName> BossGates;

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
	/** What is seen of the abilities and of what they change. */
	UPROPERTY(Transient)
	TObjectPtr<UCenizaAbilityEffects> Effects;

	Ceniza::FAbilityRunner Abilities;
	/** The switches lit by the Pulse (torches and prisms), by id. */
	TMap<FName, TWeakObjectPtr<AActor>> PulseSwitches;
	/** The invisible blockers of cracks and deep water. */
	TArray<TWeakObjectPtr<AActor>> CrackActors;
	/** Reused every step: nothing is allocated while playing once they have grown. */
	TArray<Ceniza::FPulseTarget> PulseTargets;
	TArray<Ceniza::FPulseHit> PulseHits;
	TArray<Ceniza::FLogicEvent> AbilityEvents;

	/** The height a shot in flight follows the ground at. */
	struct FShotHeight
	{
		int32 Id = 0;
		double Ground = 0.0;
	};
	TArray<FShotHeight, TInlineAllocator<Ceniza::MaxPulseShots>> ShotHeights;
	FCenizaGroundTrace GroundTrace;

	Ceniza::FSparkField Sparks;
	Ceniza::FFixedStepper Stepper;
	Ceniza::FRng Rng;
	/** The fraction of a spark the Seeker Pendant still owes. */
	double SparkCarry = 0.0;
	FDelegateHandle SparksHandle;
};
