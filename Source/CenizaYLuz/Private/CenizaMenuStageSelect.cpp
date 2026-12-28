#include "CenizaMenuStage.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "CenizaAnimInstance.h"
#include "CenizaBalance.h"
#include "CenizaCharacterAssets.h"
#include "CenizaSettingsSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

/* The choice between the twins, on the stage: what Ceniza::FSelectScene says, drawn every frame. */

namespace
{
	const FName SelectCameraTag(TEXT("Cam_Select"));
	const FName SelectAlbaTag(TEXT("SelectAlba"));
	const FName SelectCiroTag(TEXT("SelectCiro"));
	/** Scalar parameter of the Blade's material (M_Blade). */
	const FName BladeGlowName(TEXT("Glow"));
	/** Glow of a Blade that is out: still a blade, no halo. */
	constexpr float OutGlow = 1.0f;
	/** Height of the top of the head over the feet, in cm, at scale 1. */
	constexpr double HeadHeight = 178.0;
	/** Where in the idle clip each twin starts, as a share of it. */
	constexpr double IdlePhase[2] = {0.0, 0.5};
	/** How far above and below a mark the ground is looked for. */
	constexpr double GroundReach = 120.0;

	/**
	 * The map's camera, opened and tilted so the twins sit higher and smaller: room for the title above them and their names
	 * below, more of it the larger the text (Normal, Large, Extra large).
	 */
	struct FFraming
	{
		float FieldOfView;
		float PitchOffset;
	};
	constexpr FFraming Framings[] = {{41.0f, -0.8f}, {43.5f, -1.3f}, {45.5f, -1.7f}};

	/** A light of the selection, placed from the feet of its twin in world axes: it walks with the twin, never turns. */
	struct FTwinLight
	{
		FVector Offset;
		float Yaw;
		float Pitch;
		float Candelas;
		float Radius;
		float InnerCone;
		float OuterCone;
	};
	const FTwinLight KeyLight = {FVector(-220.0, -110.0, 230.0), 26.6f, -22.1f, 70.0f, 500.0f, 10.0f, 24.0f};
	const FTwinLight RimLight = {FVector(140.0, 90.0, 175.0), -147.3f, -13.5f, 260.0f, 320.0f, 12.0f, 24.0f};
	const FTwinLight* const TwinLights[2] = {&KeyLight, &RimLight};

	/** Colours as picked for the pictures: warm key, and a rim in each twin's colour. */
	const FColor KeyColour(255, 236, 214);
	const FColor RimColours[2] = {FColor(255, 60, 140), FColor(30, 225, 210)};

	FLinearColor LightColour(const FColor& Picked)
	{
		return FLinearColor(Picked.R / 255.0f, Picked.G / 255.0f, Picked.B / 255.0f);
	}
} // namespace

void ACenizaMenuStage::CreateSelectionParts()
{
	if (Lights.IsEmpty())
	{
		for (int32 Index = 0; Index < TwinCount * LightsPerTwin; ++Index)
		{
			const int32 Twin = Index / LightsPerTwin;
			const int32 Kind = Index % LightsPerTwin;
			const FTwinLight& Spec = *TwinLights[Kind];
			USpotLightComponent* Light = NewObject<USpotLightComponent>(this);
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetupAttachment(RootComponent);
			Light->IntensityUnits = ELightUnits::Candelas;
			Light->Intensity = 0.0f;
			Light->AttenuationRadius = Spec.Radius;
			Light->InnerConeAngle = Spec.InnerCone;
			Light->OuterConeAngle = Spec.OuterCone;
			Light->CastShadows = false;
			Light->RegisterComponent();
			Light->SetLightColor(LightColour(Kind == 0 ? KeyColour : RimColours[Twin]), true);
			Lights.Add(Light);
		}
	}
	if (BladeGlows.IsEmpty())
	{
		for (int32 Twin = 0; Twin < TwinCount; ++Twin)
		{
			const int32 Slot = Blades[Twin]->GetMaterialIndex(FName(CenizaCharacterAssets::BladeSlotName));
			UMaterialInstanceDynamic* Glow = Slot != INDEX_NONE ? Blades[Twin]->CreateAndSetMaterialInstanceDynamic(Slot) : nullptr;
			if (Glow && FullGlow <= 0.0f)
			{
				Glow->GetScalarParameterValue(BladeGlowName, FullGlow);
			}
			BladeGlows.Add(Glow);
		}
	}
}

FVector ACenizaMenuStage::GetTwinPlace(int32 Twin, double StepCm) const
{
	return FMath::Lerp(MarkPlace[Twin], StepPlace[Twin], StepCm / Ceniza::SelectStepCm);
}

bool ACenizaMenuStage::BeginSelection(Ceniza::ETextSize TextSize)
{
	if (!Frame(SelectCameraTag, SelectAlbaTag, SelectCiroTag))
	{
		return false;
	}
	const FFraming& Framing = Framings[FMath::Clamp(static_cast<int32>(TextSize), 0, static_cast<int32>(UE_ARRAY_COUNT(Framings)) - 1)];
	CameraPlace = Camera->GetComponentLocation();
	CameraRest.Pitch += Framing.PitchOffset;
	Camera->SetFieldOfView(Framing.FieldOfView);

	FCenizaAnimTuning Tuning;
	CenizaBalance::LoadAnimTuning(Tuning);
	Ceniza::FSelectOptions Options;
	Options.WalkSpeed = Tuning.Anim.WalkSpeed;
	if (const UCenizaSettingsSubsystem* Current = Settings.Get())
	{
		Options.bReduceMotion = Current->IsReduceMotion();
		Options.bReduceFlashing = Current->GetSettings().bReduceFlashing;
	}

	TArray<UAnimSequence*> Clips;
	Clips.SetNumZeroed(Ceniza::AnimClipCount);
	for (const Ceniza::EAnimClip Clip : {Ceniza::EAnimClip::Idle, Ceniza::EAnimClip::Walk})
	{
		Clips[static_cast<int32>(Clip)] = LoadObject<UAnimSequence>(nullptr, *CenizaCharacterAssets::ClipPath(Clip));
	}

	for (int32 Twin = 0; Twin < TwinCount; ++Twin)
	{
		MarkPlace[Twin] = Bodies[Twin]->GetComponentLocation();
		MarkYaw[Twin] = Bodies[Twin]->GetComponentRotation().Yaw;
		const FVector Ahead = MarkPlace[Twin] + (CameraPlace - MarkPlace[Twin]).GetSafeNormal2D() * Ceniza::SelectStepCm;
		// The ground one step forward may be a little higher or lower than the mark.
		FHitResult Ground;
		const FVector Reach(0.0, 0.0, GroundReach);
		StepPlace[Twin] = GetWorld()->LineTraceSingleByChannel(Ground, Ahead + Reach, Ahead - Reach, ECC_Visibility)
							  ? FVector(Ahead.X, Ahead.Y, Ground.ImpactPoint.Z)
							  : Ahead;

		const UAnimSequence* Idle = Clips[static_cast<int32>(Ceniza::EAnimClip::Idle)];
		IdleSeconds[Twin] = Idle ? Idle->GetPlayLength() * IdlePhase[Twin] : 0.0;
		if (Bodies[Twin]->GetSkeletalMeshAsset())
		{
			Bodies[Twin]->SetAnimInstanceClass(UCenizaAnimInstance::StaticClass());
			if (UCenizaAnimInstance* Anim = Cast<UCenizaAnimInstance>(Bodies[Twin]->GetAnimInstance()))
			{
				Anim->SetClips(Clips);
			}
		}
	}

	CreateSelectionParts();
	OnSelectionDone.Unbind();
	Selection.Start(Options);
	bSelecting = true;
	SetDriftAllowed(false);
	ApplySelection();
	// Once their glow is the one the selection starts with.
	ShowBlades(true);
	return true;
}

void ACenizaMenuStage::EndSelection()
{
	if (!bSelecting)
	{
		return;
	}
	bSelecting = false;
	OnSelectionDone.Unbind();
	for (USpotLightComponent* Light : Lights)
	{
		Light->SetIntensity(0.0f);
	}
	for (int32 Twin = 0; Twin < TwinCount; ++Twin)
	{
		SetBladeGlow(Twin, 1.0);
		PlayIdle(Twin);
	}
	ShowBlades(false);
	// The title's own camera and marks.
	Frame(MenuCameraTag, MenuAlbaTag, MenuCiroTag);
	UpdateTick();
}

void ACenizaMenuStage::SetBladeGlow(int32 Twin, double Brightness)
{
	if (BladeGlows.IsValidIndex(Twin) && BladeGlows[Twin])
	{
		// Squared: a glow this strong would otherwise look full from the first moment.
		const float Share = static_cast<float>(Brightness * Brightness);
		BladeGlows[Twin]->SetScalarParameterValue(BladeGlowName, FMath::Lerp(OutGlow, FullGlow, Share));
	}
}

void ACenizaMenuStage::ApplySelection()
{
	for (int32 Twin = 0; Twin < TwinCount; ++Twin)
	{
		const Ceniza::FSelectTwinView View = Selection.GetTwin(Twin);
		const FVector Feet = GetTwinPlace(Twin, View.StepCm);
		const double ToCamera = (CameraPlace - StepPlace[Twin]).Rotation().Yaw;
		const double Yaw = MarkYaw[Twin] + FMath::FindDeltaAngleDegrees(MarkYaw[Twin], ToCamera) * View.Facing + View.TurnDegrees;
		Bodies[Twin]->SetWorldLocationAndRotation(Feet, FRotator(0.0, Yaw, 0.0));

		if (UCenizaAnimInstance* Anim = Cast<UCenizaAnimInstance>(Bodies[Twin]->GetAnimInstance()))
		{
			Ceniza::FAnimPose Pose;
			Pose.Count = 2;
			Pose.Layers[0] = {Ceniza::EAnimClip::Idle, IdleSeconds[Twin], 1.0 - View.WalkWeight, true};
			Pose.Layers[1] = {Ceniza::EAnimClip::Walk, View.WalkSeconds, View.WalkWeight, true};
			Anim->SetFrame(Pose, 1.0);
		}
		SetBladeGlow(Twin, View.Blade);

		for (int32 Kind = 0; Kind < LightsPerTwin; ++Kind)
		{
			const int32 Index = Twin * LightsPerTwin + Kind;
			if (Lights.IsValidIndex(Index))
			{
				const FTwinLight& Spec = *TwinLights[Kind];
				Lights[Index]->SetWorldLocationAndRotation(Feet + Spec.Offset, FRotator(Spec.Pitch, Spec.Yaw, 0.0f));
				Lights[Index]->SetIntensity(static_cast<float>(Spec.Candelas * View.Light));
			}
		}
	}
	const FVector Side = FRotationMatrix(CameraRest).GetUnitAxis(EAxis::Y);
	Camera->SetWorldLocation(CameraPlace + Side * Selection.GetCameraShift());
}

bool ACenizaMenuStage::GetTwinOnScreen(const APlayerController& Player, int32 Twin, FCenizaTwinOnScreen& Out) const
{
	if (!bSelecting || Twin < 0 || Twin >= TwinCount)
	{
		return false;
	}
	int32 Width = 0;
	int32 Height = 0;
	Player.GetViewportSize(Width, Height);
	if (Width <= 0 || Height <= 0)
	{
		return false;
	}
	const FVector Feet = Bodies[Twin]->GetComponentLocation();
	const FVector Head = Feet + FVector(0.0, 0.0, HeadHeight * Bodies[Twin]->GetComponentScale().Z);
	const auto Project = [&Player, Width, Height](const FVector& Place, FVector2D& Share)
	{
		FVector2D Pixel;
		if (!UGameplayStatics::ProjectWorldToScreen(&Player, Place, Pixel))
		{
			return false;
		}
		Share = FVector2D(Pixel.X / Width, Pixel.Y / Height);
		return true;
	};
	return Project(Head, Out.Head) && Project(Feet, Out.Feet) && Project(StepPlace[Twin], Out.ForwardFeet);
}
