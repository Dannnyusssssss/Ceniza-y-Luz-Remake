#include "CenizaMenuStage.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "CenizaCharacterAssets.h"
#include "CenizaMenu.h"
#include "CenizaSettingsSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaMenuStage, Log, All);

namespace
{
	const TCHAR* const TwinIds[ACenizaMenuStage::TwinCount] = {TEXT("Alba"), TEXT("Ciro")};
	/** Where in the idle clip each twin starts, as a share of it: they must not breathe in step. */
	constexpr float TwinPhase[ACenizaMenuStage::TwinCount] = {0.0f, 0.5f};
	/** Same custom stencil value as the playable character: the post-process contour skips it (its hull draws the line). */
	constexpr int32 TwinStencilValue = 1;

	int32 TwinIndex(FName CharacterId)
	{
		for (int32 Index = 0; Index < ACenizaMenuStage::TwinCount; ++Index)
		{
			if (CharacterId == FName(TwinIds[Index]))
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	void PrepareMesh(UPrimitiveComponent& Mesh)
	{
		Mesh.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh.SetGenerateOverlapEvents(false);
		Mesh.SetRenderCustomDepth(true);
		Mesh.SetCustomDepthStencilValue(TwinStencilValue);
		Mesh.SetReceivesDecals(false);
	}
} // namespace

const FName ACenizaMenuStage::MenuCameraTag(TEXT("Cam_Menu"));
const FName ACenizaMenuStage::MenuAlbaTag(TEXT("MenuAlba"));
const FName ACenizaMenuStage::MenuCiroTag(TEXT("MenuCiro"));

ACenizaMenuStage::ACenizaMenuStage()
{
	// It ticks only while the camera drifts or the selection is up.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->bConstrainAspectRatio = false;

	for (int32 Twin = 0; Twin < TwinCount; ++Twin)
	{
		Bodies[Twin] = CreateDefaultSubobject<USkeletalMeshComponent>(*FString::Printf(TEXT("Body%d"), Twin));
		Bodies[Twin]->SetupAttachment(RootComponent);
		Blades[Twin] = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Blade%d"), Twin));
		Blades[Twin]->SetupAttachment(Bodies[Twin]);
		PrepareMesh(*Bodies[Twin]);
		PrepareMesh(*Blades[Twin]);
	}
}

ACenizaMenuStage* ACenizaMenuStage::Find(const UWorld& World)
{
	const TActorIterator<ACenizaMenuStage> It(&World);
	return It ? *It : nullptr;
}

ACenizaMenuStage* ACenizaMenuStage::Open(UWorld& World, bool& bOutNew)
{
	bOutNew = false;
	if (ACenizaMenuStage* Existing = Find(World))
	{
		return Existing;
	}
	ACenizaMenuStage* Stage = World.SpawnActor<ACenizaMenuStage>();
	if (!Stage)
	{
		return nullptr;
	}
	if (const UGameInstance* Instance = World.GetGameInstance())
	{
		Stage->Settings = Instance->GetSubsystem<UCenizaSettingsSubsystem>();
	}
	if (!Stage->Frame(MenuCameraTag, MenuAlbaTag, MenuCiroTag))
	{
		Stage->Destroy();
		return nullptr;
	}
	for (int32 Twin = 0; Twin < TwinCount; ++Twin)
	{
		Stage->Dress(Twin);
	}
	Stage->ShowBlades(false);
	bOutNew = true;
	return Stage;
}

AActor* ACenizaMenuStage::FindTagged(FName Tag) const
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(Tag))
		{
			return *It;
		}
	}
	return nullptr;
}

bool ACenizaMenuStage::Frame(FName CameraTag, FName AlbaTag, FName CiroTag)
{
	const ACameraActor* View = Cast<ACameraActor>(FindTagged(CameraTag));
	const AActor* Marks[TwinCount] = {FindTagged(AlbaTag), FindTagged(CiroTag)};
	if (!View || !Marks[0] || !Marks[1])
	{
		UE_LOG(LogCenizaMenuStage, Warning, TEXT("This map has no menu scene (%s, %s, %s)."), *CameraTag.ToString(), *AlbaTag.ToString(),
			*CiroTag.ToString());
		return false;
	}
	CameraRest = View->GetActorRotation();
	Camera->SetWorldLocationAndRotation(View->GetActorLocation(), CameraRest);
	Camera->SetFieldOfView(View->GetCameraComponent()->FieldOfView);
	for (int32 Twin = 0; Twin < TwinCount; ++Twin)
	{
		// A mark stands on the ground, and the origin of the mesh is at its feet.
		Bodies[Twin]->SetWorldLocationAndRotation(
			Marks[Twin]->GetActorLocation(), FRotator(0.0f, Marks[Twin]->GetActorRotation().Yaw, 0.0f));
	}
	ApplyDrift();
	return true;
}

void ACenizaMenuStage::Dress(int32 Twin)
{
	const FName Id(TwinIds[Twin]);
	USkeletalMeshComponent& Body = *Bodies[Twin];
	float Scale = 1.0f;
	if (!CenizaCharacterAssets::ApplyBody(Body, Id, Scale))
	{
		return;
	}
	CenizaCharacterAssets::ApplyBlade(*Blades[Twin], Body, Id);
	PlayIdle(Twin);
}

void ACenizaMenuStage::ShowBlades(bool bShow)
{
	for (UStaticMeshComponent* Blade : Blades)
	{
		Blade->SetVisibility(bShow);
	}
}

void ACenizaMenuStage::PlayIdle(int32 Twin)
{
	USkeletalMeshComponent& Body = *Bodies[Twin];
	UAnimSequence* Idle = LoadObject<UAnimSequence>(nullptr, *CenizaCharacterAssets::ClipPath(Ceniza::EAnimClip::Idle));
	if (Idle && Body.GetSkeletalMeshAsset())
	{
		Body.SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Body.PlayAnimation(Idle, true);
		Body.SetPosition(Idle->GetPlayLength() * TwinPhase[Twin], false);
	}
}

void ACenizaMenuStage::ViewFrom(APlayerController& Player)
{
	Player.SetViewTarget(this);
}

bool ACenizaMenuStage::IsReduceMotion() const
{
	const UCenizaSettingsSubsystem* Current = Settings.Get();
	return Current && Current->IsReduceMotion();
}

void ACenizaMenuStage::SetDriftAllowed(bool bAllowed)
{
	bDriftAllowed = bAllowed;
	UpdateTick();
	ApplyDrift();
}

void ACenizaMenuStage::UpdateTick()
{
	SetActorTickEnabled(bDriftAllowed || bSelecting);
}

void ACenizaMenuStage::ApplyDrift()
{
	double Turn = IsReduceMotion() ? 0.0 : Ceniza::GetMenuDrift(DriftSeconds);
	if (PinnedShare.IsSet())
	{
		Turn = PinnedShare.GetValue() * Ceniza::MenuDriftDegrees;
	}
	Camera->SetWorldRotation(CameraRest + FRotator(0.0, Turn, 0.0));
}

void ACenizaMenuStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// The drift only advances while it shows, so it goes on from where it stopped, with no jump.
	if (bDriftAllowed && !IsReduceMotion())
	{
		DriftSeconds += DeltaSeconds;
	}
	ApplyDrift();
	if (bSelecting)
	{
		Selection.Advance(DeltaSeconds);
		for (double& Clock : IdleSeconds)
		{
			Clock += DeltaSeconds;
		}
		ApplySelection();
		if (Selection.IsDone() && OnSelectionDone.IsBound())
		{
			// Last: what it does may leave the level.
			const FSimpleDelegate Done = OnSelectionDone;
			OnSelectionDone.Unbind();
			Done.Execute();
		}
	}
}

FName ACenizaMenuStage::GetTwinId(int32 Twin)
{
	return Twin >= 0 && Twin < TwinCount ? FName(TwinIds[Twin]) : NAME_None;
}

USkeletalMeshComponent* ACenizaMenuStage::GetBody(FName CharacterId) const
{
	const int32 Twin = TwinIndex(CharacterId);
	return Twin != INDEX_NONE ? Bodies[Twin].Get() : nullptr;
}

UStaticMeshComponent* ACenizaMenuStage::GetBlade(FName CharacterId) const
{
	const int32 Twin = TwinIndex(CharacterId);
	return Twin != INDEX_NONE ? Blades[Twin].Get() : nullptr;
}

#if !UE_BUILD_SHIPPING
void ACenizaMenuStage::DebugPinDrift(TOptional<double> Share)
{
	PinnedShare = Share;
	ApplyDrift();
}
#endif
