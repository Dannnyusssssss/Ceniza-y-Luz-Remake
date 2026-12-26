#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"

#include "CenizaGuardianView.h"

#include "CenizaGuardianAnimInstance.generated.h"

class UAnimSequence;

/** Draws the pose Ceniza::FGuardianAnimator decides: up to two of the Guardian's clips, blended. No Animation Blueprint. */
UCLASS(Transient, NotBlueprintable)
class UCenizaGuardianAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UCenizaGuardianAnimInstance();

	/** Indexed by Ceniza::EGuardianClip; a missing clip (null) is skipped. */
	void SetClips(const TArray<UAnimSequence*>& InClips);

	/** The pose to draw; Alpha is the share of the logic step already elapsed. */
	void SetFrame(const Ceniza::FGuardianPose& InPose, double Alpha);

	const Ceniza::FGuardianPose& GetPose() const { return Pose; }

	double GetTimeOffset() const { return TimeOffset; }

	UAnimSequence* GetClip(Ceniza::EGuardianClip Clip) const;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Clips;

	Ceniza::FGuardianPose Pose;
	double TimeOffset = 0.0;
};
