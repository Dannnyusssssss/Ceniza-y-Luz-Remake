#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "CenizaSelection.h"
#include "CenizaSettings.h"

#include "CenizaMenuStage.generated.h"

class APlayerController;
class UCameraComponent;
class UCenizaSettingsSubsystem;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class USpotLightComponent;
class UStaticMeshComponent;

/** Where a twin of the selection is on screen, as shares (0 to 1) of the game's view. */
struct FCenizaTwinOnScreen
{
	/** Top of the head, and the feet, now. */
	FVector2D Head = FVector2D::ZeroVector;
	FVector2D Feet = FVector2D::ZeroVector;
	/** The feet once it has come all the way forward: the lowest they get. */
	FVector2D ForwardFeet = FVector2D::ZeroVector;
};

/**
 * The scene behind the menus: the two twins, dressed as the playable character, on marks of the map and seen through a
 * camera of its own that copies one of the map's. On the title their hands are empty (the only Blade there is the one on
 * the altar of the map); theirs show in the selection. It exists only while nobody is playing: the screens create it, and it
 * goes away with its level.
 *
 * The map gives the places by actor tag (a camera and one point per twin, see Content/Python/zones_menu.py), so the same
 * stage serves the title and the character selection: Frame() with other tags. In the selection the twins move, light up
 * and put their Blades out as Ceniza::FSelectScene says (CenizaMenuStageSelect.cpp).
 */
UCLASS(Transient, NotPlaceable)
class ACenizaMenuStage : public AActor
{
	GENERATED_BODY()

public:
	/** The twins, in the order of their components. */
	static constexpr int32 TwinCount = 2;

	/** Tags of the title scene. */
	static const FName MenuCameraTag;
	static const FName MenuAlbaTag;
	static const FName MenuCiroTag;

	ACenizaMenuStage();

	/**
	 * The stage of this world, creating it on the title marks if there is none. Null if the map has no title scene. bOutNew
	 * says it was just created.
	 */
	static ACenizaMenuStage* Open(UWorld& World, bool& bOutNew);

	/** The stage of this world, if there is one. */
	static ACenizaMenuStage* Find(const UWorld& World);

	/** Takes the view of this camera of the map and puts the twins on these points. False (no change) if one is missing. */
	bool Frame(FName CameraTag, FName AlbaTag, FName CiroTag);

	/** The player sees the scene through the stage's camera (a cut: the camera is never moved for the player in game). */
	void ViewFrom(APlayerController& Player);

	/** The camera drifts slowly, or stays as it is. It also stays centred with "Reduce motion". */
	void SetDriftAllowed(bool bAllowed);

	/** Body and Blade of a twin by character id ("Alba", "Ciro"); null for another id. */
	USkeletalMeshComponent* GetBody(FName CharacterId) const;
	UStaticMeshComponent* GetBlade(FName CharacterId) const;

	/** Row name of a twin of the selection (0 Alba, 1 Ciro). */
	static FName GetTwinId(int32 Twin);

	/**
	 * Takes the selection's camera and marks, lights each twin and hands them to the selection rules, with Alba in focus. The
	 * framing leaves more room around the twins the larger the text. False (the title scene stays) if the map has none.
	 */
	bool BeginSelection(Ceniza::ETextSize TextSize);

	/** Back to the title scene, with nothing of the selection left on the twins. */
	void EndSelection();

	/** The selection under way; null outside it. The screen moves the focus, turns and confirms through it. */
	Ceniza::FSelectScene* GetSelection() { return bSelecting ? &Selection : nullptr; }

	/** Runs once when the choice is made and the chosen Blade is out. Set it before confirming. */
	FSimpleDelegate OnSelectionDone;

	/** False outside the selection or if it cannot be told where the twin is. */
	bool GetTwinOnScreen(const APlayerController& Player, int32 Twin, FCenizaTwinOnScreen& Out) const;

	virtual void Tick(float DeltaSeconds) override;

#if !UE_BUILD_SHIPPING
	/** Development: holds the drift at a share of its swing (-1 to 1), for pictures of both ends. Unset: drifts again. */
	void DebugPinDrift(TOptional<double> Share);
#endif

private:
	/** The key (warm) and the rim (the twin's colour) of each twin. */
	static constexpr int32 LightsPerTwin = 2;

	void Dress(int32 Twin);
	/** The Blades in the twins' hands: only the selection shows them. */
	void ShowBlades(bool bShow);
	/** The idle clip on its own, as the title shows the twins. */
	void PlayIdle(int32 Twin);
	void ApplyDrift();
	bool IsReduceMotion() const;
	AActor* FindTagged(FName Tag) const;
	void UpdateTick();

	/** CenizaMenuStageSelect.cpp. */
	void CreateSelectionParts();
	void ApplySelection();
	void SetBladeGlow(int32 Twin, double Brightness);
	/** The feet of a twin this far towards the camera from its mark. */
	FVector GetTwinPlace(int32 Twin, double StepCm) const;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Bodies[TwinCount];

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Blades[TwinCount];

	UPROPERTY(Transient)
	TArray<TObjectPtr<USpotLightComponent>> Lights;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> BladeGlows;

	Ceniza::FSelectScene Selection;
	/** Per twin, in the selection: the mark (place and yaw), the ground one step forward and the idle clock. */
	FVector MarkPlace[TwinCount] = {FVector::ZeroVector, FVector::ZeroVector};
	FVector StepPlace[TwinCount] = {FVector::ZeroVector, FVector::ZeroVector};
	double MarkYaw[TwinCount] = {0.0, 0.0};
	double IdleSeconds[TwinCount] = {0.0, 0.0};
	/** Where the selection's camera stands before leaning to a side. */
	FVector CameraPlace = FVector::ZeroVector;
	/** Glow of the Blade's material as the art made it: the selection dims from it. */
	float FullGlow = 0.0f;
	bool bSelecting = false;

	TWeakObjectPtr<UCenizaSettingsSubsystem> Settings;
	/** Where the camera rests, before drifting. */
	FRotator CameraRest = FRotator::ZeroRotator;
	double DriftSeconds = 0.0;
	TOptional<double> PinnedShare;
	bool bDriftAllowed = false;
};
