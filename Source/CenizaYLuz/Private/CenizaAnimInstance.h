#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"

#include "CenizaAnimSelector.h"

#include "CenizaAnimInstance.generated.h"

class UAnimSequence;

/**
 * Animation of the player's skeletal mesh, with no Animation Blueprint. The pose is not decided here: Ceniza::FAnimSelector (pure
 * logic, 60 Hz) says which clips play, at what time and with what weight, and this class only draws it. Its proxy samples up to
 * two clips of the shared set and blends them by weight.
 *
 * The game layer gives it the clips once (SetClips) and, every frame, the selector's pose with the render offset (SetFrame):
 * the pose is the one of the last logic step, and the render draws between the previous step and that one, as it does with the
 * facing (offset = (Alpha - 1) steps, so the clip time stays in step with the interpolated position).
 */
UCLASS(Transient, NotBlueprintable)
class UCenizaAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UCenizaAnimInstance();

	/** The nine clips, indexed by Ceniza::EAnimClip. A missing clip (null) is skipped when drawing. */
	void SetClips(const TArray<UAnimSequence*>& InClips);

	/** Fills ClipLength of Params from the clips (seconds). The clips the instance does not have count as 0. */
	void ReadClipLengths(Ceniza::FAnimParams& Params) const;

	/** The pose to draw this frame; Alpha in [0, 1) is the share of the logic step already elapsed (FFixedStepResult::Alpha). */
	void SetFrame(const Ceniza::FAnimPose& InPose, double Alpha);

	const Ceniza::FAnimPose& GetPose() const { return Pose; }

	/** Time offset, in seconds, added to the time of every layer when it is drawn (zero or negative). */
	double GetTimeOffset() const { return TimeOffset; }

	UAnimSequence* GetClip(Ceniza::EAnimClip Clip) const;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Clips;

	Ceniza::FAnimPose Pose;
	double TimeOffset = 0.0;
};
