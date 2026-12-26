#include "CenizaArenaSubsystem.h"
#include "CenizaBossSubsystem.h"
#include "CenizaEnemyActor.h"
#include "CenizaEnemyAssets.h"
#include "CenizaFeedbackSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaLock, Log, All);

using namespace Ceniza;

namespace
{
	/** Same stencil as the characters: the post-process contour skips the mark too. */
	constexpr int32 LockMarkerStencilValue = 1;
	/** The stick (or camera keys) must go past this to switch the target, and come back below the other to switch again. */
	constexpr double SwitchPushThreshold = 0.7;
	constexpr double SwitchRearmThreshold = 0.3;
	/** Colour of the mark: saturated yellow, the one that stands out most on purple and green. */
	const FLinearColor MarkerColor(1.0f, 0.85f, 0.0f, 1.0f);
} // namespace

/*
 * The target lock on the game side. Ceniza::FTargetLock only CHOOSES the target; here the character faces it (through the motion's
 * intent: the camera is never touched) and a mark floats over it. Pressing the lock button picks the nearest enemy in front of the
 * camera or lets go; with a target held, pushing the look stick (or a camera key) to a side moves to the next enemy on that side.
 */

ACenizaEnemy* ACenizaPlayerCharacter::GetLockedEnemy() const
{
	return (ArenaSubsystem && Lock.HasTarget()) ? ArenaSubsystem->FindEnemy(Lock.GetTargetId()) : nullptr;
}

void ACenizaPlayerCharacter::GatherLockCandidates()
{
	if (ArenaSubsystem)
	{
		ArenaSubsystem->GatherLockCandidates(LockCandidates);
	}
	else
	{
		LockCandidates.Reset();
	}
	if (BossSubsystem)
	{
		BossSubsystem->GatherLockCandidates(LockCandidates);
	}
}

bool ACenizaPlayerCharacter::GetLockedSpot(FVector& OutMark, FName& OutNameKey) const
{
	if (!Lock.HasTarget())
	{
		return false;
	}
	if (BossSubsystem && BossSubsystem->GetLockSpot(Lock.GetTargetId(), OutMark, OutNameKey))
	{
		return true;
	}
	const ACenizaEnemy* Enemy = GetLockedEnemy();
	if (!Enemy)
	{
		return false;
	}
	OutMark =
		Enemy->GetActorLocation() + FVector(0.0, 0.0, Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + LockMarkerTuning.Height);
	OutNameKey = Enemy->GetDef().NameKey;
	return true;
}

void ACenizaPlayerCharacter::LoadLockMarker()
{
	UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, CenizaEnemyAssets::LockMarkerMeshPath);
	if (!Shape)
	{
		UE_LOG(LogCenizaLock, Error, TEXT("The lock mark mesh was not found (%s): the lock works but shows no mark."),
			CenizaEnemyAssets::LockMarkerMeshPath);
		return;
	}
	LockMarker->SetStaticMesh(Shape);
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, CenizaEnemyAssets::LockMarkerMaterialPath))
	{
		// Its own instance: a bright, saturated yellow and a strong glow (from the data) so it stands out from the purple enemies and the
		// green ground. The glow is constant: nothing pulses.
		if (UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, this))
		{
			Dynamic->SetVectorParameterValue(TEXT("MarkerColor"), MarkerColor);
			Dynamic->SetScalarParameterValue(TEXT("Strength"), static_cast<float>(LockMarkerTuning.Strength));
			LockMarker->SetMaterial(0, Dynamic);
		}
		else
		{
			LockMarker->SetMaterial(0, Material);
		}
	}
	else
	{
		UE_LOG(LogCenizaLock, Warning, TEXT("The lock mark material was not found (%s)."), CenizaEnemyAssets::LockMarkerMaterialPath);
	}
	LockMarker->SetRelativeScale3D(FVector(static_cast<float>(FMath::Max(LockMarkerTuning.Scale, 0.1))));
	LockMarker->SetRenderCustomDepth(true);
	LockMarker->SetCustomDepthStencilValue(LockMarkerStencilValue);
}

void ACenizaPlayerCharacter::OnLockPressed()
{
	if (!bReady || !ArenaSubsystem || IsDefeated())
	{
		return;
	}
	const FVector Location = GetActorLocation();
	GatherLockCandidates();
	SideEvents.Reset();
	const bool bHolds = Lock.Toggle(FVector2D(Location.X, Location.Y), Rig.Yaw, LockCandidates, LockParams, StepCounter, SideEvents);
	UE_LOG(
		LogCenizaLock, Log, TEXT("Lock: %s (target %d)."), bHolds ? TEXT("held") : TEXT("let go or nobody in range"), Lock.GetTargetId());
}

void ACenizaPlayerCharacter::ReleaseLock()
{
	SideEvents.Reset();
	Lock.Release(StepCounter, SideEvents);
	if (LockMarker)
	{
		LockMarker->SetVisibility(false);
	}
}

void ACenizaPlayerCharacter::OnLookStickReleased()
{
	bStickSwitchArmed = true;
}

void ACenizaPlayerCharacter::TrySwitchLock(double StickX)
{
	if (!Lock.HasTarget() || !ArenaSubsystem)
	{
		return;
	}
	if (FMath::Abs(StickX) < SwitchRearmThreshold)
	{
		bStickSwitchArmed = true;
		return;
	}
	if (!bStickSwitchArmed || FMath::Abs(StickX) < SwitchPushThreshold)
	{
		return;
	}
	bStickSwitchArmed = false;
	const FVector Location = GetActorLocation();
	GatherLockCandidates();
	SideEvents.Reset();
	if (Lock.Switch(StickX > 0.0 ? 1 : -1, FVector2D(Location.X, Location.Y), LockCandidates, LockParams, StepCounter, SideEvents))
	{
		UE_LOG(LogCenizaLock, Log, TEXT("Lock: switched to %d."), Lock.GetTargetId());
	}
}

void ACenizaPlayerCharacter::StepLock(FPlayerIntent& Intent)
{
	if (!Lock.HasTarget())
	{
		return;
	}
	const FVector Location = GetActorLocation();
	const FVector2D Position(Location.X, Location.Y);
	GatherLockCandidates();
	SideEvents.Reset();
	Lock.Update(FixedStepSeconds, Position, LockCandidates, LockParams, StepCounter, SideEvents);
	double Yaw = 0.0;
	if (Lock.HasTarget() && Lock.GetFacingYaw(Position, Yaw))
	{
		// The body looks at the target; the camera stays where the player put it.
		Intent.bFaceTarget = true;
		Intent.TargetYaw = Yaw;
	}
}

void ACenizaPlayerCharacter::UpdateLockMarker(float DeltaSeconds)
{
	FVector Spot = FVector::ZeroVector;
	FName NameKey;
	if (!GetLockedSpot(Spot, NameKey) || !LockMarker->GetStaticMesh())
	{
		if (LockMarker->IsVisible())
		{
			LockMarker->SetVisibility(false);
		}
		return;
	}
	// With "Reduce motion" the mark does not bob: it floats still.
	const bool bStill = (FeedbackSubsystem && FeedbackSubsystem->IsReduceMotion()) || !(LockMarkerTuning.BobAmplitude > 0.0);
	LockMarkerClock += DeltaSeconds;
	const double Bob = bStill ? 0.0 : FMath::Sin(LockMarkerClock * LockMarkerTuning.BobSpeed) * LockMarkerTuning.BobAmplitude;
	const FVector Where = Spot + FVector(0.0, 0.0, Bob);
	LockMarker->SetWorldLocation(Where);
	// With the camera close the mark would fill the screen: it shrinks with its depth from where the rig puts the camera.
	const FVector Back = CameraBackDirection(Rig);
	const FVector Eye = CameraArm->GetComponentLocation() + FVector(0.0, 0.0, Rig.Raise) + Back * Rig.Distance;
	const double Size =
		FMath::Max(LockMarkerTuning.Scale, 0.1) * MarkerDepthScale(FVector::DotProduct(Eye - Where, Back), LockMarkerTuning.ReferenceDepth);
	LockMarker->SetRelativeScale3D(FVector(static_cast<float>(Size)));
	if (!LockMarker->IsVisible())
	{
		LockMarker->SetVisibility(true);
		UE_LOG(LogCenizaLock, Verbose, TEXT("Lock mark shown over %s at %s."), *NameKey.ToString(), *Where.ToString());
	}
}
