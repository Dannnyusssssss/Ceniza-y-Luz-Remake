#include "CenizaCombatEffectsSubsystem.h"

#include "CenizaArenaSubsystem.h"
#include "CenizaCombatSubsystem.h"
#include "CenizaEnemyActor.h"
#include "CenizaFeedbackSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaCombatEffects, Log, All);

using namespace Ceniza;

namespace
{
	/* Only the look: sizes in cm and times in seconds, not game balance. */

	/** How far above and below the floor a mark reaches: the ground rises and falls along the way of a wave. */
	constexpr double LaneDepth = 140.0;
	constexpr double RingDepth = 60.0;
	constexpr double FrontHalfLength = 80.0;
	constexpr double RingRadius = 105.0;
	/** Over the warnings of the boss. */
	constexpr int32 MarkSortOrder = 11;
	/** How finely the end of a lane is looked for behind a wall. */
	constexpr int32 WallSearchSteps = 6;

	/** The rocks of a front, across it (share of its half width), ahead of its line and how tall. */
	constexpr int32 RockCount = 5;
	constexpr double RockAcross[RockCount] = {-0.8, -0.42, 0.0, 0.42, 0.8};
	constexpr double RockAhead[RockCount] = {-38.0, -12.0, 16.0, -12.0, -38.0};
	constexpr double RockHeight[RockCount] = {44.0, 66.0, 94.0, 66.0, 44.0};
	constexpr double RockWidth = 42.0;
	constexpr double SettleSeconds = 0.35;

	constexpr double ShieldSeconds = 0.5;
	constexpr double ShieldSize = 120.0;
	constexpr double ShieldAhead = 30.0;
	constexpr double ShieldRise = 105.0;
	constexpr double ShieldDim = 0.6;

	/** The one soft flash of a perfect dodge: how long and how much brighter than the rim at rest. */
	constexpr double FlashSeconds = 0.35;
	constexpr double FlashBoost = 1.6;
	/** The share of the Blade, from the grip, that has no rim (the hilt). */
	constexpr double HiltShare = 0.2;

	const TCHAR* const LanePath = TEXT("/Game/VFX/MI_WaveLane.MI_WaveLane");
	const TCHAR* const FrontPath = TEXT("/Game/VFX/MI_WaveFront.MI_WaveFront");
	const TCHAR* const RingPath = TEXT("/Game/VFX/MI_GuardRing.MI_GuardRing");
	const TCHAR* const SignPath = TEXT("/Game/VFX/M_CombatSign.M_CombatSign");
	const TCHAR* const HaloPath = TEXT("/Game/VFX/M_BladeHalo.M_BladeHalo");
	const TCHAR* const QuadPath = TEXT("/Game/VFX/SM_CombatQuad.SM_CombatQuad");
	const TCHAR* const RockPath = TEXT("/Game/Props/Cave/SM_CaveBoulder.SM_CaveBoulder");

	const FName HalfLengthName(TEXT("HalfLength"));
	const FName HalfWidthName(TEXT("HalfWidth"));
	const FName ProgressName(TEXT("Progress"));
	const FName StrengthName(TEXT("Strength"));

	template<typename T>
	T* LoadPart(const TCHAR* Path)
	{
		T* Found = LoadObject<T>(nullptr, Path);
		if (!Found)
		{
			UE_LOG(LogCenizaCombatEffects, Error, TEXT("Not found: %s. Run import.ps1 -Script build_combat_fx.py."), Path);
		}
		return Found;
	}

	void Place(FCenizaFloorMark& Mark, const FVector& Where, double YawRadians, double Depth, double HalfWidth, double HalfLength)
	{
		if (!Mark.Decal || !Mark.Material)
		{
			return;
		}
		Mark.Decal->DecalSize = FVector(Depth, HalfWidth, HalfLength);
		// Looking down, with its top toward the way it points.
		Mark.Decal->SetWorldLocationAndRotation(Where, FRotator(-90.0, FMath::RadiansToDegrees(YawRadians), 0.0));
		Mark.Material->SetScalarParameterValue(HalfWidthName, static_cast<float>(HalfWidth));
		Mark.Material->SetScalarParameterValue(HalfLengthName, static_cast<float>(HalfLength));
		Mark.Decal->MarkRenderStateDirty();
		Mark.Decal->SetVisibility(true);
	}

	void Hide(FCenizaFloorMark& Mark)
	{
		if (Mark.Decal)
		{
			Mark.Decal->SetVisibility(false);
		}
	}
} // namespace

bool UCenizaCombatEffectsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UCenizaCombatEffectsSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCenizaCombatEffectsSubsystem, STATGROUP_Tickables);
}

void UCenizaCombatEffectsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Feedback = InWorld.GetGameInstance() ? InWorld.GetGameInstance()->GetSubsystem<UCenizaFeedbackSubsystem>() : nullptr;
	if (UCenizaArenaSubsystem* Arena = InWorld.GetSubsystem<UCenizaArenaSubsystem>())
	{
		Arena->OnArenaEvent.AddUObject(this, &UCenizaCombatEffectsSubsystem::OnArenaEvent);
	}
	if (UCenizaCombatSubsystem* Combat = InWorld.GetSubsystem<UCenizaCombatSubsystem>())
	{
		Combat->OnPulseResisted.AddUObject(this, &UCenizaCombatEffectsSubsystem::OnPulseResisted);
	}
}

void UCenizaCombatEffectsSubsystem::Deinitialize()
{
	Lanes.Reset();
	Fronts.Reset();
	Shields.Reset();
	ShieldLeft.Reset();
	GuardRing = FCenizaFloorMark();
	BladeHalo = nullptr;
	BladeHaloMaterial = nullptr;
	Holder = nullptr;
	Super::Deinitialize();
}

bool UCenizaCombatEffectsSubsystem::LoadAssets()
{
	if (bAssetsTried)
	{
		return bAssetsLoaded;
	}
	bAssetsTried = true;
	LaneMaterial = LoadPart<UMaterialInterface>(LanePath);
	FrontMaterial = LoadPart<UMaterialInterface>(FrontPath);
	RingMaterial = LoadPart<UMaterialInterface>(RingPath);
	SignMaterial = LoadPart<UMaterialInterface>(SignPath);
	HaloMaterial = LoadPart<UMaterialInterface>(HaloPath);
	Quad = LoadPart<UStaticMesh>(QuadPath);
	RockMesh = LoadPart<UStaticMesh>(RockPath);
	FActorSpawnParameters Parameters;
	Parameters.ObjectFlags |= RF_Transient;
	Holder = GetWorld()->SpawnActor<AActor>(Parameters);
	bAssetsLoaded = Holder != nullptr;
	return bAssetsLoaded;
}

FCenizaFloorMark UCenizaCombatEffectsSubsystem::MakeMark(UMaterialInterface* Base)
{
	FCenizaFloorMark Mark;
	if (!Base || !Holder)
	{
		return Mark;
	}
	Mark.Material = UMaterialInstanceDynamic::Create(Base, Holder);
	Mark.Decal = NewObject<UDecalComponent>(Holder);
	Mark.Decal->SetFadeScreenSize(0.0f);
	Mark.Decal->SetSortOrder(MarkSortOrder);
	Mark.Decal->SetDecalMaterial(Mark.Material);
	Mark.Decal->SetVisibility(false);
	Mark.Decal->RegisterComponent();
	return Mark;
}

UStaticMeshComponent* UCenizaCombatEffectsSubsystem::MakeMesh(UStaticMesh* Mesh, UMaterialInterface* Material)
{
	if (!Mesh || !Holder)
	{
		return nullptr;
	}
	UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(Holder);
	Component->SetStaticMesh(Mesh);
	for (int32 Slot = 0; Material && Slot < Mesh->GetStaticMaterials().Num(); ++Slot)
	{
		Component->SetMaterial(Slot, Material);
	}
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetGenerateOverlapEvents(false);
	Component->SetCanEverAffectNavigation(false);
	Component->SetCastShadow(false);
	Component->SetReceivesDecals(false);
	Component->SetMobility(EComponentMobility::Movable);
	Component->SetVisibility(false);
	Component->RegisterComponent();
	return Component;
}

void UCenizaCombatEffectsSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	ACenizaPlayerCharacter* Character = Cast<ACenizaPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0));
	if (!Character || !LoadAssets())
	{
		return;
	}
	if (Player.Get() != Character)
	{
		BindPlayer(*Character);
	}
	if (const UCenizaArenaSubsystem* Arena = World->GetSubsystem<UCenizaArenaSubsystem>())
	{
		UpdateLanes(*Arena);
		UpdateWaves(*Arena, DeltaTime);
	}
	UpdateGuardRing(*Character);
	UpdateBladeHalo(*Character, DeltaTime);
	UpdateShields(DeltaTime);
}

void UCenizaCombatEffectsSubsystem::BindPlayer(ACenizaPlayerCharacter& Character)
{
	Player = &Character;
	Character.OnPerfectDodge.AddUObject(this, &UCenizaCombatEffectsSubsystem::OnPerfectDodge);
}

void UCenizaCombatEffectsSubsystem::UpdateLanes(const UCenizaArenaSubsystem& Arena)
{
	const FEnemyTactics& Tactics = Arena.GetData().Rules.Tactics;
	int32 Used = 0;
	Arena.ForEachActiveEnemy(
		[this, &Tactics, &Used](ACenizaEnemy& Enemy)
		{
			const FEnemy& Logic = Enemy.GetLogic();
			const bool bWarning = Logic.GetPhase() == EEnemyPhase::Windup || Logic.GetPhase() == EEnemyPhase::Active;
			if (!Logic.IsWaveAttack() || !bWarning || !(Tactics.WaveRange > 0.0))
			{
				return;
			}
			if (!Lanes.IsValidIndex(Used))
			{
				Lanes.Add(MakeMark(LaneMaterial));
			}
			const FVector2D From = Logic.GetPosition();
			const FVector2D Way = Logic.GetWaveDirection();
			const double Feet = Enemy.GetActorLocation().Z - Enemy.GetSimpleCollisionHalfHeight();
			// As far as the wave will really get: its range, or the wall that will stop it.
			const auto IsBlocked = [this, &From, &Way, Feet](double Length)
			{
				return WallTrace.IsWallBetween(*GetWorld(), FVector(From.X, From.Y, Feet), From + Way * Length,
					UCenizaCombatSubsystem::BladeLineRadius, UCenizaCombatSubsystem::BladeLineHeight, nullptr);
			};
			double Length = Tactics.WaveRange;
			if (IsBlocked(Length))
			{
				double Clear = 0.0;
				for (int32 Step = 0; Step < WallSearchSteps; ++Step)
				{
					const double Middle = (Clear + Length) * 0.5;
					(IsBlocked(Middle) ? Length : Clear) = Middle;
				}
			}
			FCenizaFloorMark& Lane = Lanes[Used++];
			const FVector2D Centre = From + Way * (Length * 0.5);
			Place(Lane, FVector(Centre.X, Centre.Y, Feet), FMath::Atan2(Way.Y, Way.X), LaneDepth, Tactics.WaveHalfWidth, Length * 0.5);
			if (Lane.Material)
			{
				const double Progress = Logic.GetPhase() == EEnemyPhase::Windup ? Logic.GetWindupProgress() : 1.0;
				Lane.Material->SetScalarParameterValue(ProgressName, static_cast<float>(Progress));
			}
		});
	for (int32 Index = Used; Index < Lanes.Num(); ++Index)
	{
		Hide(Lanes[Index]);
	}
}

void UCenizaCombatEffectsSubsystem::UpdateWaves(const UCenizaArenaSubsystem& Arena, float DeltaTime)
{
	const TConstArrayView<FShockwave> Waves = Arena.GetShockwaves().GetWaves();
	for (const FShockwave& Wave : Waves)
	{
		FCenizaWaveFront* Front = Fronts.FindByPredicate([&Wave](const FCenizaWaveFront& Each) { return Each.WaveId == Wave.Id; });
		if (!Front)
		{
			Front = Fronts.FindByPredicate([](const FCenizaWaveFront& Each) { return Each.WaveId == INDEX_NONE && !(Each.Settle > 0.0); });
		}
		if (!Front)
		{
			if (Fronts.Num() >= MaxLiveShockwaves || !RockMesh)
			{
				continue;
			}
			Front = &Fronts.AddDefaulted_GetRef();
			Front->Mark = MakeMark(FrontMaterial);
			for (int32 Rock = 0; Rock < RockCount; ++Rock)
			{
				Front->Rocks.Add(MakeMesh(RockMesh, nullptr));
			}
		}
		Front->WaveId = Wave.Id;
		Front->Direction = Wave.Direction;
		Front->HalfWidth = Wave.HalfWidth;
		Arena.GetShockwaveGround(Wave.Id, Front->Ground);
	}
	for (FCenizaWaveFront& Front : Fronts)
	{
		const FShockwave* Wave = Waves.FindByPredicate([&Front](const FShockwave& Each) { return Each.Id == Front.WaveId; });
		double Height = 1.0;
		FVector2D At = FVector2D::ZeroVector;
		if (Wave)
		{
			At = Wave->GetFront();
			Place(Front.Mark, FVector(At.X, At.Y, Front.Ground), FMath::Atan2(Front.Direction.Y, Front.Direction.X), LaneDepth,
				Front.HalfWidth, FrontHalfLength);
		}
		else
		{
			// Gone: what a wall stopped sinks where it is; the rest goes at once.
			Front.WaveId = INDEX_NONE;
			Front.Settle = FMath::Max(Front.Settle - DeltaTime, 0.0);
			Height = Front.Settle / SettleSeconds;
			Hide(Front.Mark);
		}
		const FVector2D Side(-Front.Direction.Y, Front.Direction.X);
		for (int32 Index = 0; Index < Front.Rocks.Num(); ++Index)
		{
			UStaticMeshComponent* Rock = Front.Rocks[Index];
			if (!Rock)
			{
				continue;
			}
			const bool bShow = Wave != nullptr || Height > 0.0;
			Rock->SetVisibility(bShow);
			if (!bShow)
			{
				continue;
			}
			const FBoxSphereBounds Bounds = Rock->GetStaticMesh()->GetBounds();
			const FVector Extent = Bounds.BoxExtent.ComponentMax(FVector(1.0));
			const FVector Scale(RockWidth * 0.5 / Extent.X, RockWidth * 0.5 / Extent.Y, RockHeight[Index] * 0.5 / Extent.Z);
			const double Base = Front.Ground - (Bounds.Origin.Z - Extent.Z) * Scale.Z - RockHeight[Index] * (0.15 + 0.85 * (1.0 - Height));
			if (Wave)
			{
				const FVector2D Spot = At + Side * (Front.HalfWidth * RockAcross[Index]) + Front.Direction * RockAhead[Index];
				Rock->SetWorldTransform(FTransform(FRotator(0.0, 67.0 * Index, 0.0), FVector(Spot.X, Spot.Y, Base), Scale));
			}
			else
			{
				const FVector Where = Rock->GetComponentLocation();
				Rock->SetWorldLocation(FVector(Where.X, Where.Y, Base));
			}
		}
	}
}

void UCenizaCombatEffectsSubsystem::OnArenaEvent(const FLogicEvent& Event)
{
	// A wave a wall stopped: its rocks stay a moment against it, unless "Reduce motion" leaves the sinking out.
	if (Event.Type != ELogicEventType::ShockwaveEnded || !(Event.Value > 0.5f) || (Feedback && Feedback->IsReduceMotion()))
	{
		return;
	}
	if (FCenizaWaveFront* Front = Fronts.FindByPredicate([&Event](const FCenizaWaveFront& Each) { return Each.WaveId == Event.SourceId; }))
	{
		Front->Settle = SettleSeconds;
	}
}

void UCenizaCombatEffectsSubsystem::UpdateGuardRing(const ACenizaPlayerCharacter& Character)
{
	const FPlayerHealth& Health = Character.GetHealth();
	if (!Health.IsGuarded() || Health.IsDefeated())
	{
		Hide(GuardRing);
		return;
	}
	if (!GuardRing.Decal)
	{
		GuardRing = MakeMark(RingMaterial);
	}
	// It stays the same way round: a still shape under the feet, not one that turns with the character.
	const FVector Where = Character.GetActorLocation() - FVector(0.0, 0.0, Character.GetSimpleCollisionHalfHeight());
	Place(GuardRing, Where, 0.0, RingDepth, RingRadius, RingRadius);
}

void UCenizaCombatEffectsSubsystem::UpdateBladeHalo(const ACenizaPlayerCharacter& Character, float DeltaTime)
{
	FlashLeft = FMath::Max(FlashLeft - DeltaTime, 0.0);
	UStaticMeshComponent* Blade = Character.GetBladeMesh();
	UStaticMesh* Shape = Blade ? Blade->GetStaticMesh() : nullptr;
	const bool bShow = Shape && Blade->IsVisible() && !Character.IsDefeated() && Character.GetCombatKit().IsCounterReady();
	if (BladeHalo && (BladeHalo->GetAttachParent() != Blade || BladeHalo->GetStaticMesh() != Shape))
	{
		BladeHalo->DestroyComponent();
		BladeHalo = nullptr;
	}
	if (!bShow)
	{
		if (BladeHalo)
		{
			BladeHalo->SetVisibility(false);
		}
		return;
	}
	if (!BladeHalo && HaloMaterial)
	{
		BladeHaloMaterial = UMaterialInstanceDynamic::Create(HaloMaterial, Holder);
		BladeHalo = MakeMesh(Shape, BladeHaloMaterial);
		if (!BladeHalo)
		{
			return;
		}
		BladeHalo->AttachToComponent(Blade, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		// The origin of the mesh is the grip: its bounds lie toward the tip.
		const FBoxSphereBounds Bounds = Shape->GetBounds();
		const FVector Axis = Bounds.Origin.GetSafeNormal();
		const double End = FVector::DotProduct(Bounds.Origin, Axis) + FVector::DotProduct(Bounds.BoxExtent, Axis.GetAbs());
		BladeHaloMaterial->SetVectorParameterValue(TEXT("Axis"), FLinearColor(Axis.X, Axis.Y, Axis.Z, 0.0f));
		BladeHaloMaterial->SetScalarParameterValue(TEXT("Start"), static_cast<float>(End * HiltShare));
		BladeHaloMaterial->SetScalarParameterValue(TEXT("End"), static_cast<float>(End));
	}
	if (BladeHalo)
	{
		BladeHalo->SetVisibility(true);
		// The flash rises and falls; at rest the rim is steady.
		const double Flash = FlashLeft > 0.0 ? FMath::Sin(UE_DOUBLE_PI * (1.0 - FlashLeft / FlashSeconds)) : 0.0;
		BladeHaloMaterial->SetScalarParameterValue(StrengthName, static_cast<float>(1.0 + FlashBoost * Flash));
	}
}

void UCenizaCombatEffectsSubsystem::OnPerfectDodge()
{
	// Refused with "Reduce flashing" or with three flashes already in this second: the rim alone says it then.
	if (Feedback && Feedback->AuthorizeFlash())
	{
		FlashLeft = FlashSeconds;
	}
}

void UCenizaCombatEffectsSubsystem::OnPulseResisted(int32 EnemyId, const FVector& EnemyLocation)
{
	const ACenizaPlayerCharacter* Character = Player.Get();
	const UCenizaArenaSubsystem* Arena = GetWorld()->GetSubsystem<UCenizaArenaSubsystem>();
	const ACenizaEnemy* Enemy = Arena ? Arena->FindEnemy(EnemyId) : nullptr;
	if (!Character || !Enemy || !LoadAssets())
	{
		return;
	}
	int32 Index = ShieldLeft.IndexOfByPredicate([](double Left) { return !(Left > 0.0); });
	if (Index == INDEX_NONE)
	{
		UStaticMeshComponent* Made = MakeMesh(Quad, SignMaterial ? UMaterialInstanceDynamic::Create(SignMaterial, Holder) : nullptr);
		if (!Made)
		{
			return;
		}
		Index = Shields.Add(Made);
		ShieldLeft.Add(0.0);
	}
	const FVector Toward = (Character->GetActorLocation() - EnemyLocation).GetSafeNormal2D();
	const double Reach = Enemy->GetSimpleCollisionRadius() + ShieldAhead;
	Shields[Index]->SetWorldLocation(EnemyLocation + Toward * Reach + FVector(0.0, 0.0, ShieldRise));
	ShieldLeft[Index] = ShieldSeconds;
	// A soft appearance is a flash too: without the limiter's leave the shield comes dimmer.
	const bool bBright = Feedback && Feedback->AuthorizeFlash();
	if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Shields[Index]->GetMaterial(0)))
	{
		Material->SetScalarParameterValue(StrengthName, bBright ? 1.0f : static_cast<float>(ShieldDim));
	}
}

void UCenizaCombatEffectsSubsystem::UpdateShields(float DeltaTime)
{
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(GetWorld(), 0);
	for (int32 Index = 0; Index < Shields.Num(); ++Index)
	{
		UStaticMeshComponent* Shield = Shields[Index];
		ShieldLeft[Index] = FMath::Max(ShieldLeft[Index] - DeltaTime, 0.0);
		const bool bShow = ShieldLeft[Index] > 0.0 && Camera;
		Shield->SetVisibility(bShow);
		if (!bShow)
		{
			continue;
		}
		// Flat to the camera, its top up (the square is 100 cm and lies on X and Y).
		const FRotator View = Camera->GetCameraRotation();
		const FVector Right = FRotationMatrix(View).GetUnitAxis(EAxis::Y);
		const FVector Down = -FRotationMatrix(View).GetUnitAxis(EAxis::Z);
		Shield->SetWorldRotation(FRotationMatrix::MakeFromXY(Right, Down).Rotator());
		// It opens out a little as it appears, unless "Reduce motion".
		const double Age = ShieldSeconds - ShieldLeft[Index];
		const bool bStill = Feedback && Feedback->IsReduceMotion();
		const double Pop = bStill ? 1.0 : 0.8 + 0.2 * FMath::Min(Age / (ShieldSeconds * 0.25), 1.0);
		Shield->SetWorldScale3D(FVector(ShieldSize * 0.01 * Pop));
	}
}
