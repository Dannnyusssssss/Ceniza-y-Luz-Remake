#include "CenizaArenaSubsystem.h"

#include "CenizaTravelSubsystem.h"
#include "CenizaAdventureSubsystem.h"
#include "CenizaBalance.h"
#include "CenizaBossSubsystem.h"
#include "CenizaCombatSubsystem.h"
#include "CenizaEnemyActor.h"
#include "CenizaEnemyAssets.h"
#include "CenizaEnemyProjectile.h"
#include "CenizaPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/GameInstance.h"
#include "Engine/TargetPoint.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaArena, Log, All);

using namespace Ceniza;

namespace
{
	/** Seed of the arena's generator: the same arena plays the same way every run (development builds can set -ArenaSeed=). */
	constexpr uint64 DefaultArenaSeed = 20261121;
	/** Events a step can report: waves, windups, attacks, defeats of a dozen enemies. Reserved up front. */
	constexpr int32 EventReserve = 64;
	constexpr int32 OrderReserve = 16;
	constexpr int32 TurnListReserve = 32;
	/** Logic ids of the enemies start here; the practice dummy is 1. */
	constexpr int32 FirstEnemyId = 1000;
} // namespace

bool UCenizaArenaSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UCenizaArenaSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Events.Reserve(EventReserve);
	Orders.Reserve(OrderReserve);
	Contacts.Reserve(MaxLiveProjectiles);
	TurnList.Reserve(TurnListReserve);
}

void UCenizaArenaSubsystem::Deinitialize()
{
	StopArena();
	Super::Deinitialize();
}

TStatId UCenizaArenaSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCenizaArenaSubsystem, STATGROUP_Tickables);
}

bool UCenizaArenaSubsystem::CollectSpawnPoints()
{
	struct FPoint
	{
		int32 Index;
		FVector Location;
	};
	TArray<FPoint> Found;
	const FName SpawnTag(CenizaEnemyAssets::SpawnPointTag);
	for (TActorIterator<ATargetPoint> It(GetWorld()); It; ++It)
	{
		if (!It->ActorHasTag(SpawnTag))
		{
			continue;
		}
		// The index comes from the tag Spawn<i>; without one the point goes after the numbered ones.
		int32 Index = MAX_int32;
		for (const FName& Tag : It->Tags)
		{
			FString Text = Tag.ToString();
			if (Text.RemoveFromStart(CenizaEnemyAssets::SpawnIndexTagPrefix) && Text.IsNumeric())
			{
				Index = FCString::Atoi(*Text);
				break;
			}
		}
		Found.Add({Index, It->GetActorLocation()});
	}
	Found.StableSort([](const FPoint& A, const FPoint& B) { return A.Index < B.Index; });

	SpawnPoints3D.Reset();
	SpawnPoints2D.Reset();
	for (const FPoint& Point : Found)
	{
		SpawnPoints3D.Add(Point.Location);
		SpawnPoints2D.Add(FVector2D(Point.Location.X, Point.Location.Y));
	}
	return !SpawnPoints3D.IsEmpty();
}

bool UCenizaArenaSubsystem::Prepare(APawn& InPlayer)
{
	if (!CenizaEnemyData::LoadAll(Data))
	{
		UE_LOG(LogCenizaArena, Error, TEXT("The arena data has problems (see the errors above): what is wrong is left out."));
	}
	if (Data.Enemies.IsEmpty())
	{
		UE_LOG(LogCenizaArena, Error, TEXT("There are no enemies in the data."));
		return false;
	}
	FCenizaAnimTuning AnimTuning;
	AnimFade = CenizaBalance::LoadAnimTuning(AnimTuning) ? AnimTuning.Anim.BlendAction : 0.0;

	uint64 Seed = DefaultArenaSeed;
#if !UE_BUILD_SHIPPING
	FParse::Value(FCommandLine::Get(), TEXT("ArenaSeed="), Seed);
#endif
	Rng = FRng(Seed);
	StepIndex = 0;
	NextEnemyId = FirstEnemyId;
	Stepper.Reset();
	Events.Reset();
	Projectiles.Clear();
	ClearShockwaves();
	PlayerReach = 0.0;
	const UGameInstance* Instance = GetWorld()->GetGameInstance();
	UCenizaAdventureSubsystem* Adventure = Instance ? Instance->GetSubsystem<UCenizaAdventureSubsystem>() : nullptr;
	if (const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr)
	{
		PlayerReach = Catalog->Pulse.Range + Catalog->Pulse.Radius;
	}
	Player = &InPlayer;
	bPlayerAlive = true;
	Combat = GetWorld()->GetSubsystem<UCenizaCombatSubsystem>();
	if (Combat)
	{
		Combat->OnEnemyDefeated.AddUObject(this, &UCenizaArenaSubsystem::HandleDefeated);
	}
	return true;
}

bool UCenizaArenaSubsystem::StartArena(APawn* InPlayer)
{
	StopArena();
	if (!InPlayer || !GetWorld() || !Prepare(*InPlayer))
	{
		return false;
	}
	if (Data.Waves.IsEmpty() || !CollectSpawnPoints())
	{
		UE_LOG(LogCenizaArena, Error, TEXT("The arena has no waves or the map no TargetPoint tagged %s: it does not start."),
			CenizaEnemyAssets::SpawnPointTag);
		StopArena();
		return false;
	}

	// The practice arena goes on lap after lap, tougher each time.
	Data.Arena.bLoop = true;
	Runner.Reset(Data.Arena, Data.Waves);
	Prewarm();

	bRunning = true;
	UE_LOG(LogCenizaArena, Log, TEXT("Arena started: %d enemy kinds, %d waves, %d spawn points."), Data.Enemies.Num(),
		Runner.GetWaveCount(), SpawnPoints2D.Num());
	return true;
}

bool UCenizaArenaSubsystem::StartRoaming(APawn* InPlayer, TConstArrayView<FCenizaRoamSpawn> Spawns)
{
	StopArena();
	if (!InPlayer || !GetWorld() || !Prepare(*InPlayer))
	{
		return false;
	}
	bRoaming = true;
	bRunning = true;
	RoamSpawns = TArray<FCenizaRoamSpawn>(Spawns);
	ResetRoaming(false);
	UE_LOG(LogCenizaArena, Log, TEXT("Zone enemies in place: %d."), GetActiveEnemyCount());
	return true;
}

void UCenizaArenaSubsystem::ResetRoaming(bool bRise)
{
	if (!bRunning || !bRoaming)
	{
		return;
	}
	for (ACenizaEnemy* Enemy : EnemyPool)
	{
		if (Enemy && Enemy->IsActive())
		{
			Enemy->Deactivate();
		}
	}
	ReleaseAllProjectiles();
	ClearShockwaves();
	Projectiles.Clear();
	bPlayerAlive = true;
	for (const FCenizaRoamSpawn& Spawn : RoamSpawns)
	{
		if (ACenizaEnemy* Enemy = AcquireEnemy(Spawn.Kind))
		{
			Enemy->Activate(NextEnemyId++, Spawn.Location, Spawn.YawRadians, 1.0, true, bRise);
		}
		else
		{
			UE_LOG(LogCenizaArena, Error, TEXT("Could not create an enemy of kind %s."), *Spawn.Kind.ToString());
		}
	}
}

void UCenizaArenaSubsystem::StopArena()
{
	if (Combat)
	{
		Combat->OnEnemyDefeated.RemoveAll(this);
	}
	for (ACenizaEnemy* Enemy : EnemyPool)
	{
		if (Enemy && Enemy->IsActive())
		{
			Enemy->Deactivate();
		}
	}
	ReleaseAllProjectiles();
	ClearShockwaves();
	Projectiles.Clear();
	bRunning = false;
	bRoaming = false;
	RoamSpawns.Reset();
}

bool UCenizaArenaSubsystem::RetryWave()
{
	if (!IsWaveMode())
	{
		return false;
	}
	for (ACenizaEnemy* Enemy : EnemyPool)
	{
		if (Enemy && Enemy->IsActive())
		{
			Enemy->Deactivate();
		}
	}
	ReleaseAllProjectiles();
	ClearShockwaves();
	Projectiles.Clear();
	bPlayerAlive = true;
	const bool bRestarted = Runner.RetryCurrentWave();
	UE_LOG(LogCenizaArena, Log, TEXT("Retry: wave %d starts over."), Runner.GetWaveNumber());
	return bRestarted;
}

void UCenizaArenaSubsystem::SpawnEnemy(const FSpawnOrder& Order, const FVector2D& PlayerPos)
{
	ACenizaEnemy* Enemy = AcquireEnemy(Order.Kind);
	if (!Enemy)
	{
		// The wave still counts it: an enemy that cannot appear must not hold the arena for ever.
		UE_LOG(LogCenizaArena, Error, TEXT("Could not create an enemy of kind %s: it counts as defeated."), *Order.Kind.ToString());
		Runner.NotifyEnemyDefeated();
		return;
	}
	const FVector Point = SpawnPoints3D[FMath::Clamp(Order.PointIndex, 0, SpawnPoints3D.Num() - 1)];
	const FVector2D ToPlayer = PlayerPos - FVector2D(Point.X, Point.Y);
	const double Yaw = FMath::Atan2(ToPlayer.Y, ToPlayer.X);
	Enemy->Activate(NextEnemyId++, Point, Yaw, Order.HealthFactor, false);
}

void UCenizaArenaSubsystem::HandleDefeated(int32 EnemyId)
{
	if (!bRoaming && FindEnemy(EnemyId))
	{
		Runner.NotifyEnemyDefeated();
	}
}

void UCenizaArenaSubsystem::RunStep()
{
	++StepIndex;
	Events.Reset();

	const APawn* Hero = Player.Get();
	const FVector HeroLocation = Hero->GetActorLocation();
	FEnemyContext Context;
	Context.PlayerPos = FVector2D(HeroLocation.X, HeroLocation.Y);
	Context.bPlayerAlive = bPlayerAlive;
	if (const UCenizaBossSubsystem* Boss = GetWorld()->GetSubsystem<UCenizaBossSubsystem>())
	{
		Context.ClosedRoom = Boss->GetClosedRoom();
	}
	FProjectileTarget Target;
	Target.Position = Context.PlayerPos;
	if (const UCapsuleComponent* Capsule = Hero->FindComponentByClass<UCapsuleComponent>())
	{
		Context.PlayerRadius = Capsule->GetScaledCapsuleRadius();
		Target.Radius = Context.PlayerRadius;
	}
	if (const ACenizaPlayerCharacter* Character = Cast<ACenizaPlayerCharacter>(Hero))
	{
		Target.bInvulnerable = Character->IsInvulnerable();
		Context.bDodgeWindow = Target.bDodgeWindow = Character->GetDodgeOrigin(Context.DodgeOrigin);
		Target.DodgeOrigin = Context.DodgeOrigin;
	}

	// The waves: when one starts, its enemies appear at points not too close to the player.
	Orders.Reset();
	if (!bRoaming)
	{
		Runner.Advance(FixedStepSeconds, SpawnPoints2D, Context.PlayerPos, Rng, StepIndex, Events, Orders);
	}
	for (const FSpawnOrder& Order : Orders)
	{
		SpawnEnemy(Order, Context.PlayerPos);
	}

	// Who may attack in this step, before anyone moves.
	ShareTurns(Context);

	FEnemyOutput Out;
	for (ACenizaEnemy* Enemy : EnemyPool)
	{
		if (!Enemy || !Enemy->IsActive())
		{
			continue;
		}
		Enemy->StepLogic(Context, Rng, StepIndex, Events, Out);
		if (Out.bStrike)
		{
			const bool bCounted = !StrikeHandler.IsBound() || StrikeHandler.Execute(Enemy->GetLogic().GetId(), Out.Strike);
			if (!StrikeHandler.IsBound())
			{
				UE_LOG(LogCenizaArena, Log, TEXT("Enemy %d struck the player (%.0f quarters of heart)."), Enemy->GetLogic().GetId(),
					Out.Strike.Damage);
			}
			if (bCounted)
			{
				Enemy->GetLogic().MarkStrikeLanded();
			}
		}
		if (Out.bNearMiss)
		{
			OnAttackDodged.Broadcast(Out.Strike.Attack);
		}
		if (Out.bFireProjectile)
		{
			FireProjectile(*Enemy, Out.Projectile);
		}
		if (Out.bStartWave)
		{
			StartShockwave(*Enemy, Out.Wave);
		}
		if (Enemy->GetLogic().IsDead())
		{
			Enemy->Deactivate();
		}
	}
	StepProjectiles(Target);
	StepShockwaves(Target);
	HandleEvents();
}

void UCenizaArenaSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bRunning)
	{
		return;
	}
	if (!Player.IsValid())
	{
		UE_LOG(LogCenizaArena, Log, TEXT("The player is gone: the arena stops."));
		StopArena();
		return;
	}
	// While a journey has the control nothing moves against the player; the time is let go by, not saved up.
	const bool bHeld = UCenizaTravelSubsystem::HoldsWorld(GetWorld());
	const FFixedStepResult Result = Stepper.Advance(DeltaTime);
	for (int32 Step = 0; !bHeld && Step < Result.Steps; ++Step)
	{
		RunStep();
	}
	for (ACenizaEnemy* Enemy : EnemyPool)
	{
		if (Enemy && Enemy->IsActive())
		{
			Enemy->UpdateFrame(bHeld ? 0.0f : DeltaTime, bHeld ? 1.0 : Result.Alpha);
		}
	}
}
