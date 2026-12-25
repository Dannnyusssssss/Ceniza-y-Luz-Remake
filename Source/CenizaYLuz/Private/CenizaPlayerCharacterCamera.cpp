#include "CenizaPlayerCharacter.h"

#include "CenizaMovement.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/StaticArray.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"

/*
 * The third-person camera on the game side.
 */

using namespace Ceniza;

namespace
{
	/** Bones that mark where the body is in the current pose. */
	const FName BodyBones[] = {TEXT("head"), TEXT("pelvis"), TEXT("hand_l"), TEXT("hand_r")};
} // namespace

void ACenizaPlayerCharacter::UpdateCamera(double Dt)
{
	const UWorld* World = GetWorld();
	// The usual target point; the raise is added on top (the arm's TargetOffset).
	const FVector Pivot = CameraArm->GetComponentLocation();
	const FVector Back = CameraBackDirection(Rig);
	const double Reach = Tuning.Camera.Distance + Tuning.Camera.CollisionMargin;
	const FCollisionShape Probe = FCollisionShape::MakeSphere(Tuning.CameraProbeRadius);
	// Characters are not walls: the sweeps that look for something solid go through them.
	FCollisionResponseParams SolidOnly;
	SolidOnly.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);

	const auto SweepBack = [&](double Raise)
	{
		const FVector Start = Pivot + FVector(0.0, 0.0, Raise);
		const FVector End = Start + Back * Reach;
		FCameraObstacles Found;
		FHitResult Hit;
		if (!World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Camera, Probe, CameraTraceParams))
		{
			return Found;
		}
		const UPrimitiveComponent* Struck = Hit.GetComponent();
		if (!Struck || Struck->GetCollisionObjectType() != ECC_Pawn)
		{
			Found.Solid = Hit.Distance;
			return Found;
		}
		Found.Soft = Hit.Distance;
		if (World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Camera, Probe, CameraTraceParams, SolidOnly))
		{
			Found.Solid = Hit.Distance;
		}
		return Found;
	};
	const auto SweepUp = [&](double Height)
	{
		FHitResult Hit;
		const bool bHit = World->SweepSingleByChannel(
			Hit, Pivot, Pivot + FVector(0.0, 0.0, Height), FQuat::Identity, ECC_Camera, Probe, CameraTraceParams, SolidOnly);
		return bHit ? static_cast<double>(Hit.Distance) : NoObstacle;
	};

	Ceniza::UpdateCamera(Rig, SweepBack, SweepUp, Dt, Tuning.Camera);
	CameraArm->TargetOffset = FVector(0.0, 0.0, Rig.Raise);
	CameraArm->TargetArmLength = static_cast<float>(Rig.Distance);
}

void ACenizaPlayerCharacter::UpdateCameraBodyHide(double Dt)
{
	const FVector FromFeet = CameraOffsetFromFeet(Rig, Tuning.CameraTargetHeight);
	// Where the parts of the pose are now: a roll or a flinch takes them far from the capsule's axis.
	const FVector Feet = GetActorLocation() - FVector(0.0, 0.0, Tuning.CapsuleHalfHeight);
	TStaticArray<FVector, UE_ARRAY_COUNT(BodyBones)> Points;
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		Points[Index] = GetMesh()->GetSocketLocation(BodyBones[Index]) - Feet;
	}
	const bool bHide =
		Ceniza::UpdateCameraBodyHide(BodyHide, FromFeet, MakeArrayView(Points.GetData(), Points.Num()), BodyScale, Dt, Tuning.Camera);
	if (bHide != GetMesh()->bOwnerNoSee)
	{
		// Only this camera stops seeing them (the outline is part of the mesh); the shadows stay.
		GetMesh()->SetOwnerNoSee(bHide);
		BladeMesh->SetOwnerNoSee(bHide);
	}
}

void ACenizaPlayerCharacter::ApplyLook(double RightRadians, double UpRadians)
{
	Ceniza::ApplyLook(Rig, RightRadians, UpRadians, LookSettings, Tuning.Camera);
	ApplyCameraRig();
}

void ACenizaPlayerCharacter::ApplyCameraRig()
{
	// The arm points from the camera to the target; a camera above the target looks down, so the arm pitches down.
	CameraArm->SetWorldRotation(FRotator(-FMath::RadiansToDegrees(Rig.Pitch), FMath::RadiansToDegrees(Rig.Yaw), 0.0));
	CameraArm->TargetArmLength = static_cast<float>(Rig.Distance);
}

#if !UE_BUILD_SHIPPING
void ACenizaPlayerCharacter::DebugSetCamera(double YawDegrees, double PitchDegrees, bool bSettle)
{
	if (!bReady || !FMath::IsFinite(YawDegrees) || !FMath::IsFinite(PitchDegrees))
	{
		return;
	}
	Rig.Yaw = WrapAngle(FMath::DegreesToRadians(YawDegrees));
	Rig.Pitch = FMath::Clamp(FMath::DegreesToRadians(PitchDegrees), Tuning.Camera.MinPitch, Tuning.Camera.MaxPitch);
	ApplyCameraRig();
	if (bSettle)
	{
		Rig.Distance = Tuning.Camera.Distance;
		Rig.Raise = 0.0;
		Rig.Headroom = Tuning.Camera.RaiseHeight;
		BodyHide = FCameraBodyHide();
		// Twice: the second pass starts from the distance the first one found, as a camera standing still does.
		UpdateCamera(0.0);
		UpdateCamera(0.0);
		UpdateCameraBodyHide(0.0);
		// The arm places the camera in its own tick: run it now, so the position can be read at once.
		CameraArm->TickComponent(0.0f, LEVELTICK_All, nullptr);
	}
}
#endif
