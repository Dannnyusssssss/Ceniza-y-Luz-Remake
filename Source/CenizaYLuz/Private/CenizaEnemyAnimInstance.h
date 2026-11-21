#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"

#include "CenizaEnemyAnim.h"

#include "CenizaEnemyAnimInstance.generated.h"

class UAnimSequence;

/**
 * Animation of an enemy's skeletal mesh, with no Animation Blueprint. Ceniza::FEnemyAnimator (pure logic, 60 Hz) says which clips play,
 * at what time and with what weight; this class only draws it: its proxy samples up to two of the enemy's six clips and blends them.
 * Same idea as UCenizaAnimInstance, with the enemy clip set.
 */
UCLASS(Transient, NotBlueprintable)
class UCenizaEnemyAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UCenizaEnemyAnimInstance();

	/** The six clips, indexed by Ceniza::EEnemyClip. A missing clip (null) is skipped when drawing. */
	void SetClips(const TArray<UAnimSequence*>& InClips);

	/** Fills ClipLength of Params from the clips (seconds); the missing ones count as 0. */
	void ReadClipLengths(Ceniza::FEnemyAnimParams& Params) const;

	/** The pose to draw this frame; Alpha in [0, 1) is the share of the logic step already elapsed (FFixedStepResult::Alpha). */
	void SetFrame(const Ceniza::FEnemyAnimPose& InPose, double Alpha);

	const Ceniza::FEnemyAnimPose& GetPose() const { return Pose; }

	double GetTimeOffset() const { return TimeOffset; }

	UAnimSequence* GetClip(Ceniza::EEnemyClip Clip) const;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Clips;

	Ceniza::FEnemyAnimPose Pose;
	double TimeOffset = 0.0;
};
