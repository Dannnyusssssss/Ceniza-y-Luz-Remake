#include "CenizaPlayerCharacter.h"

#include "Animation/AnimSequence.h"
#include "CenizaAnimInstance.h"
#include "CenizaCharacterAssets.h"
#include "CenizaSessionSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

/*
 * The body of the player: its mesh, Blade and clips, and every step's choice of pose and face.
 */

DEFINE_LOG_CATEGORY_STATIC(LogCenizaPlayerBody, Log, All);

using namespace Ceniza;

namespace
{
	/** Scalar parameter of the face material that picks the expression (0 neutral, 1 blink, 2 effort). */
	constexpr const TCHAR* ExpressionParameterName = TEXT("Expression");
} // namespace

void ACenizaPlayerCharacter::LoadCharacterAssets()
{
	FName Id(CenizaCharacterAssets::DefaultCharacterId);
	if (const UGameInstance* Instance = GetGameInstance())
	{
		if (const UCenizaSessionSubsystem* Session = Instance->GetSubsystem<UCenizaSessionSubsystem>())
		{
			Id = Session->GetCharacterId();
		}
	}
	CharacterId = Id;
	const FCenizaCharacterAssetPaths Paths = CenizaCharacterAssets::MakePaths(Id);

	USkeletalMesh* Body = LoadObject<USkeletalMesh>(nullptr, *Paths.Body);
	if (!Body)
	{
		UE_LOG(LogCenizaPlayerBody, Error, TEXT("Character %s: mesh not found (%s)."), *Id.ToString(), *Paths.Body);
		return;
	}
	GetMesh()->SetSkeletalMesh(Body);
	// The twins differ in height: the data scales the mesh around the feet (the capsule is the same).
	BodyScale = CenizaCharacterAssets::LoadHeightScale(Id);
	GetMesh()->SetRelativeScale3D(FVector(BodyScale));

	// The face has a material of its own, so its expression changes without touching the body's.
	const int32 FaceSlot = GetMesh()->GetMaterialIndex(FName(CenizaCharacterAssets::FaceSlotName));
	if (FaceSlot != INDEX_NONE)
	{
		FaceMaterial = GetMesh()->CreateAndSetMaterialInstanceDynamic(FaceSlot);
	}
	if (!FaceMaterial)
	{
		UE_LOG(LogCenizaPlayerBody, Warning, TEXT("Character %s: no material in the slot %s: the face stays neutral."), *Id.ToString(),
			CenizaCharacterAssets::FaceSlotName);
	}

	LoadBlade(Paths, Id);
	LoadClips();
}

void ACenizaPlayerCharacter::LoadBlade(const FCenizaCharacterAssetPaths& Paths, FName Id)
{
	UStaticMesh* Blade = LoadObject<UStaticMesh>(nullptr, *Paths.Blade);
	if (!Blade)
	{
		UE_LOG(LogCenizaPlayerBody, Warning, TEXT("Character %s: the Blade's mesh was not found (%s)."), *Id.ToString(), *Paths.Blade);
		return;
	}
	BladeMesh->SetStaticMesh(Blade);
	// The Blade's colours are the character's: their own materials in the two slots.
	UMaterialInterface* const BladeMaterial = LoadObject<UMaterialInterface>(nullptr, *Paths.BladeMaterial);
	UMaterialInterface* const HiltMaterial = LoadObject<UMaterialInterface>(nullptr, *Paths.HiltMaterial);
	if (BladeMaterial)
	{
		BladeMesh->SetMaterialByName(FName(CenizaCharacterAssets::BladeSlotName), BladeMaterial);
	}
	if (HiltMaterial)
	{
		BladeMesh->SetMaterialByName(FName(CenizaCharacterAssets::HiltSlotName), HiltMaterial);
	}
	if (!BladeMaterial || !HiltMaterial)
	{
		UE_LOG(LogCenizaPlayerBody, Warning, TEXT("Character %s: Blade materials missing (%s, %s)."), *Id.ToString(), *Paths.BladeMaterial,
			*Paths.HiltMaterial);
	}
	// On the socket of the right hand with no offset (the socket's own transform places it), scaled with the mesh.
	BladeMesh->AttachToComponent(
		GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, FName(CenizaCharacterAssets::BladeBoneName));
	// The origin of the mesh is the grip: its bounds lie toward the tip.
	BladeAxis = Blade->GetBounds().Origin.GetSafeNormal();
}

void ACenizaPlayerCharacter::LoadClips()
{
	TArray<UAnimSequence*> Clips;
	for (int32 Index = 0; Index < AnimClipCount; ++Index)
	{
		const FString Path = CenizaCharacterAssets::ClipPath(static_cast<EAnimClip>(Index));
		UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, *Path);
		if (!Clip)
		{
			UE_LOG(LogCenizaPlayerBody, Warning, TEXT("Animation not found (%s): that clip is skipped."), *Path);
		}
		Clips.Add(Clip);
	}
	AnimInstance = Cast<UCenizaAnimInstance>(GetMesh()->GetAnimInstance());
	if (!AnimInstance)
	{
		UE_LOG(LogCenizaPlayerBody, Error, TEXT("The mesh has no animation instance: the character stays in its reference pose."));
		return;
	}
	AnimInstance->SetClips(Clips);
	AnimInstance->ReadClipLengths(AnimTuning.Anim);
}

void ACenizaPlayerCharacter::StepAnimation()
{
	const bool bGrounded = !GetCharacterMovement()->IsFalling();
	// The hurt state lasts as long as its clip; the defeat holds the collapse (A_Fall).
	const bool bDefeated = Health.IsDefeated();
	const bool bHurt = !bDefeated && HurtTime < AnimTuning.Anim.ClipLength[static_cast<int32>(EAnimClip::Hurt)];
	FAnimInput AnimInput = MakeAnimInput(Motion, bGrounded, bHurt, HurtTime);
	AnimInput.bDefeated = bDefeated;
	AnimInput.DefeatTime = Health.GetTimeSinceDefeat();
	AnimInput.bDashing = bDashMoving;
	AnimInput.PulseTime = PulseAge;
	// Against a wall or a rock the legs show the speed the body really has.
	const bool bAtRest = bGrounded && !bHurt && !bDefeated && !AnimInput.bDashing && !AnimInput.bDodging && !AnimInput.bAttacking;
	BodyBlock.Step(FixedStepSeconds, AnimTuning.Anim.BlendAction, bAtRest);
	AnimInput.Speed *= BodyBlock.GetSpeedShare();
	AnimSelector.Step(AnimInput, AnimTuning.Anim);

	FFaceInput FaceInput;
	FaceInput.bHitWindowOpen = Motion.GetCombo().IsHitWindowOpen();
	FaceInput.bHurt = bHurt;
	const int32 Expression = static_cast<int32>(Face.Step(FaceInput, AnimTuning.Face, FaceRng));
	if (Expression != ShownExpression && FaceMaterial)
	{
		ShownExpression = Expression;
		FaceMaterial->SetScalarParameterValue(ExpressionParameterName, static_cast<float>(Expression));
	}
}

void ACenizaPlayerCharacter::ApplyAnimationFrame(double Alpha)
{
	if (AnimInstance)
	{
		AnimInstance->SetFrame(AnimSelector.GetPose(), Alpha);
	}
	ApplyBladeLowering();
}

void ACenizaPlayerCharacter::ApplyBladeLowering()
{
	const double Lowered = BodyBlock.GetLowered();
	if (!(Lowered > 0.0) || BladeAxis.IsZero())
	{
		if (bBladeTurned)
		{
			bBladeTurned = false;
			BladeMesh->SetRelativeRotation(FQuat::Identity);
		}
		return;
	}
	// Idle holds the Blade level, further ahead than the body: against something it points at the ground instead.
	const FQuat Hand = GetMesh()->GetSocketQuaternion(FName(CenizaCharacterAssets::BladeBoneName));
	const FQuat ToGround = FQuat::FindBetweenNormals(Hand.RotateVector(BladeAxis), FVector::DownVector);
	bBladeTurned = true;
	BladeMesh->SetRelativeRotation(Hand.Inverse() * FQuat::Slerp(FQuat::Identity, ToGround, static_cast<float>(Lowered)) * Hand);
}
