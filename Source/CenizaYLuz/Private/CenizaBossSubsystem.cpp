#include "CenizaBossSubsystem.h"

#include "CenizaTravelSubsystem.h"
#include "CenizaBalance.h"
#include "CenizaCatalog.h"
#include "CenizaCombatSubsystem.h"
#include "CenizaEnemyProjectile.h"
#include "CenizaFeedbackSubsystem.h"
#include "CenizaGuardianActor.h"
#include "CenizaPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaBoss, Log, All);

using namespace Ceniza;

/* The life of a boss fight: its start, its fixed steps and what follows from them. */

namespace
{
	/** Seed of the fight (the sparks it drops): the same fight drops the same. */
	constexpr uint64 BossSeed = 20261227;
	constexpr int32 EventReserve = 16;
	/** How far above and below the player's feet the floor of the room is looked for. */
	constexpr double RoomFloorAbove = 250.0;
	constexpr double RoomFloorBelow = 800.0;
} // namespace

bool UCenizaBossSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UCenizaBossSubsystem::Deinitialize()
{
	Stop();
	Super::Deinitialize();
}

TStatId UCenizaBossSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCenizaBossSubsystem, STATGROUP_Tickables);
}

bool UCenizaBossSubsystem::Start(ACenizaPlayerCharacter& InHero, const FGameCatalog& Catalog, bool bDefeated, FName Zone)
{
	Stop();
	const FBossRoomDef* Room = Catalog.FindBossRoom(BossIds::Guardian);
	if (bDefeated || !Room || Room->Zone != Zone || !Catalog.bHasGuardian)
	{
		return false;
	}
	UWorld* World = GetWorld();
	if (!CenizaBalance::LoadGuardianView(View))
	{
		UE_LOG(LogCenizaBoss, Error, TEXT("The GuardianView rows of DT_Balance are incomplete: run import.ps1 -DataOnly."));
	}
	Logic.Setup(Catalog.Guardian, *Room, false, BossId);

	const double Feet = InHero.GetActorLocation().Z - InHero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	double Floor = Feet;
	FCenizaGroundTrace Trace;
	if (!Trace.FindGround(*World, Room->Position, Feet + RoomFloorAbove, Feet - RoomFloorBelow, Floor))
	{
		UE_LOG(LogCenizaBoss, Warning, TEXT("No floor under the Guardian's place: it stands at the height of the player."));
		Floor = Feet;
	}

	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Guardian = World->SpawnActor<ACenizaGuardian>(
		ACenizaGuardian::StaticClass(), FVector(Room->Position.X, Room->Position.Y, Floor), FRotator::ZeroRotator, Parameters);
	if (!Guardian)
	{
		return false;
	}
	const int32 Missing = Guardian->Configure(Catalog.Guardian, View);
	Guardian->SetFloor(Floor);
	Guardian->ReadClipLengths(ClipLengths);

	Hero = &InHero;
	PlayerRadius = Catalog.PlayerRadius;
	const UGameInstance* Instance = World->GetGameInstance();
	Feedback = Instance ? Instance->GetSubsystem<UCenizaFeedbackSubsystem>() : nullptr;
	Rng = FRng(BossSeed);
	StepEvents.Reserve(EventReserve);
	Contacts.Reserve(MaxLiveProjectiles);
	// The shards of one throw, so nothing is created in the middle of the fight.
	ShardPool.Reserve(MaxLiveProjectiles);
	PrewarmShards(Catalog.Guardian.Shards.Count);
	RestartPresentation();
	StartEncounter(Catalog, *Room, Floor);
	UE_LOG(LogCenizaBoss, Log, TEXT("The Guardian waits in %s (floor %.0f, %d assets missing)."), *Zone.ToString(), Floor, Missing);
	return true;
}

void UCenizaBossSubsystem::Stop()
{
	StopEncounter();
	ClearShards();
	const UWorld* World = GetWorld();
	if (World && !World->bIsTearingDown)
	{
		if (Guardian)
		{
			Guardian->Destroy();
		}
		for (ACenizaEnemyProjectile* Actor : ShardPool)
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}
	}
	Guardian = nullptr;
	ShardPool.Reset();
	Hero.Reset();
}

void UCenizaBossSubsystem::RestartPresentation()
{
	Stepper.Reset();
	ClearShards();
	StepEvents.Reset();
	Clock = 0.0;
	bBlockedSaid = false;
	bStrikeCalm = false;
	HitFlashLeft = 0.0;
	Animator.Reset(View, ClipLengths, Logic);
	Show(0.0f, 1.0);
}

void UCenizaBossSubsystem::ResetFight()
{
	if (Guardian)
	{
		Logic.Reset();
		RestartPresentation();
		ReleaseEncounter();
		Encounter.Rearm();
	}
}

bool UCenizaBossSubsystem::IsReduceMotion() const
{
	return Feedback && Feedback->IsReduceMotion();
}

bool UCenizaBossSubsystem::IsReduceFlashing() const
{
	return Feedback && Feedback->IsReduceFlashing();
}

bool UCenizaBossSubsystem::AuthorizeFlash() const
{
	// Without the limiter nothing flashes.
	return Feedback && Feedback->AuthorizeFlash();
}

void UCenizaBossSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	ACenizaPlayerCharacter* Character = Hero.Get();
	if (!Guardian || !Character)
	{
		return;
	}
	// Still while a journey has the control (as the enemies of the arena).
	const bool bHeld = UCenizaTravelSubsystem::HoldsWorld(GetWorld());
	if (bHeld)
	{
		// A journey has the control: nobody stays shut in, whatever happens to it.
		ReleaseEncounter();
	}
	const FFixedStepResult Result = Stepper.Advance(DeltaTime);
	for (int32 Step = 0; !bHeld && Step < Result.Steps; ++Step)
	{
		RunStep(*Character);
	}
	Show(bHeld ? 0.0f : DeltaTime, bHeld ? 1.0 : Result.Alpha);
}

void UCenizaBossSubsystem::RunStep(ACenizaPlayerCharacter& Character)
{
	Clock += FixedStepSeconds;
	const FVector Location = Character.GetActorLocation();
	StepEvents.Reset();
	FVector2D DodgeOrigin;
	const bool bDodge = Character.GetDodgeOrigin(DodgeOrigin);
	Logic.Step(FixedStepSeconds, FVector2D(Location.X, Location.Y), !Character.IsDefeated(), StepIndex, StepEvents, Output,
		bDodge ? &DodgeOrigin : nullptr);
	Animator.Step(FixedStepSeconds, Logic);
	React(StepEvents, 0);
	if (Output.bStrike || Output.bNearMiss)
	{
		Strike(Character, Output.Strike);
	}
	for (const FProjectileSpawn& Shot : Output.Projectiles)
	{
		ThrowShard(Shot);
	}
	StepShards(Character);
	StepEncounter(Character);
	++StepIndex;
}

void UCenizaBossSubsystem::Strike(ACenizaPlayerCharacter& Character, const FEnemyStrike& Blow)
{
	// A near miss only counts for a perfect dodge: it reaches where the roll started, not the player.
	FVector2D Reached(Character.GetActorLocation());
	if (Output.bNearMiss && !Character.GetDodgeOrigin(Reached))
	{
		return;
	}
	// What covers from an enemy's blade covers from the sweep; the spikes come out of the ground under the player.
	if (Logic.GetAttack() == EGuardianAttack::Sweep)
	{
		UCenizaCombatSubsystem* Combat = GetWorld()->GetSubsystem<UCenizaCombatSubsystem>();
		const FVector2D At = Logic.GetPosition();
		if (Combat && Combat->IsBlowCovered(FVector(At.X, At.Y, Guardian->FloorAt(At)), Reached, PlayerRadius))
		{
			return;
		}
	}
	if (Output.bNearMiss || !Character.TakeBlow(Blow.Damage, Blow.From, BossId))
	{
		Character.NotifyAttackDodged(Blow.Attack);
	}
}

void UCenizaBossSubsystem::React(const TArray<FLogicEvent>& Events, int32 FirstEvent)
{
	for (int32 Index = FirstEvent; Index < Events.Num(); ++Index)
	{
		const FLogicEvent Event = Events[Index];
		if (Event.SourceId != BossId)
		{
			continue;
		}
		switch (Event.Type)
		{
			case ELogicEventType::BossAwake:
				OnMessage.ExecuteIfBound(TEXT("World.Guardian.Awake"));
				break;
			case ELogicEventType::BossWindup:
				bStrikeCalm = false;
				break;
			case ELogicEventType::BossStage:
				OnMessage.ExecuteIfBound(TEXT("World.Guardian.Stage"));
				break;
			case ELogicEventType::BossBlocked:
				if (!bBlockedSaid || Clock - LastBlockedSaid >= View.MessageRepeat)
				{
					bBlockedSaid = true;
					LastBlockedSaid = Clock;
					OnMessage.ExecuteIfBound(TEXT("World.Guardian.Blocked"));
				}
				break;
			case ELogicEventType::BossArmorBroken:
				// The still version has no flash: "Reduce motion", "Reduce flashing" or the limiter saying no.
				Guardian->PlayArmorBreak(IsReduceMotion() || !AuthorizeFlash());
				OnMessage.ExecuteIfBound(TEXT("World.Guardian.Broken"));
				break;
			case ELogicEventType::BossArmorBack:
				OnMessage.ExecuteIfBound(TEXT("World.Guardian.ArmorBack"));
				break;
			case ELogicEventType::BossReset:
				ClearShards();
				OnMessage.ExecuteIfBound(TEXT("World.Guardian.Reset"));
				break;
			case ELogicEventType::HitLanded:
				if (Feedback && AuthorizeFlash())
				{
					HitFlashLeft = Feedback->GetTuning().FlashDuration;
				}
				break;
			case ELogicEventType::FlashRequested:
				if (static_cast<EFlashSource>(FMath::RoundToInt(Event.Value)) == EFlashSource::BossStrike)
				{
					bStrikeCalm = IsReduceMotion() || IsReduceFlashing() || !AuthorizeFlash();
				}
				break;
			case ELogicEventType::EntityDefeated:
				ClearShards();
				OnKilled.ExecuteIfBound();
				break;
			case ELogicEventType::SparksDropped:
				OnSparks.ExecuteIfBound(Logic.GetPosition(), FMath::RoundToInt(Event.Value));
				break;
			case ELogicEventType::BossDefeated:
				OnGone.ExecuteIfBound();
				break;
			default:
				break;
		}
	}
}

void UCenizaBossSubsystem::Show(float DeltaSeconds, double Alpha)
{
	if (!Guardian)
	{
		return;
	}
	const double FlashDuration = Feedback ? Feedback->GetTuning().FlashDuration : 0.0;
	HitFlashLeft = FMath::Max(HitFlashLeft - DeltaSeconds, 0.0);
	FCenizaGuardianFrame Frame;
	Frame.Alpha = Alpha;
	Frame.HitFlash = FlashDuration > 0.0 ? HitFlashLeft / FlashDuration : 0.0;
	Frame.bReduceMotion = IsReduceMotion();
	Frame.bCalmMarks = Frame.bReduceMotion || IsReduceFlashing() || bStrikeCalm;
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Frame.CameraAt = Camera->GetCameraLocation();
	}
	Frame.DeltaSeconds = DeltaSeconds;
	Guardian->Show(Logic, Animator.GetPose(), Frame);
	ShowShards(Alpha);
}

FBox2D UCenizaBossSubsystem::GetClosedRoom() const
{
	return Guardian && Logic.GetPhase() != EGuardianPhase::Defeated ? Logic.GetRoom() : FBox2D(ForceInit);
}

FCenizaBossHud UCenizaBossSubsystem::GetHud() const
{
	FCenizaBossHud Hud;
	if (!Guardian || !Logic.IsActive())
	{
		return Hud;
	}
	Hud.bShown = true;
	Hud.NameKey = TEXT("Boss.Guardian.Name");
	Hud.Health = FMath::CeilToInt(Logic.GetHealth());
	Hud.MaxHealth = FMath::RoundToInt(Logic.GetParams().MaxHealth);
	Hud.Fraction = Logic.GetHealthFraction();
	Hud.SecondStageAt = Logic.GetParams().SecondStageAt;
	Hud.Stage = Logic.GetStage();
	Hud.bArmored = Logic.IsArmored();
	Hud.bStaggered = Logic.GetPhase() == EGuardianPhase::Stagger;
	if (Logic.GetPhase() == EGuardianPhase::Windup || Logic.GetPhase() == EGuardianPhase::Strike)
	{
		switch (Logic.GetAttack())
		{
			case EGuardianAttack::Sweep:
				Hud.WarningKey = TEXT("World.Guardian.Windup.Sweep");
				break;
			case EGuardianAttack::Spikes:
				Hud.WarningKey = TEXT("World.Guardian.Windup.Spikes");
				break;
			case EGuardianAttack::Shards:
				Hud.WarningKey = TEXT("World.Guardian.Windup.Shards");
				break;
		}
	}
	return Hud;
}
