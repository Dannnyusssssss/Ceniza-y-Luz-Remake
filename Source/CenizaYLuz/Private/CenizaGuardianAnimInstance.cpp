#include "CenizaGuardianAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "CenizaFixedStep.h"

/** Samples and blends the layers; it keeps its own copy of what the game thread gave the instance. */
struct FCenizaGuardianAnimProxy : public FAnimInstanceProxy
{
	FCenizaGuardianAnimProxy(UAnimInstance* InInstance) : FAnimInstanceProxy(InInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
		if (const UCenizaGuardianAnimInstance* Instance = Cast<UCenizaGuardianAnimInstance>(InAnimInstance))
		{
			Pose = Instance->GetPose();
			TimeOffset = Instance->GetTimeOffset();
			for (int32 Index = 0; Index < Ceniza::GuardianClipCount; ++Index)
			{
				Clips[Index] = Instance->GetClip(static_cast<Ceniza::EGuardianClip>(Index));
			}
		}
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		const UAnimSequence* Main = Clips[static_cast<int32>(Pose.Layers[0].Clip)];
		const UAnimSequence* Old = Pose.Count > 1 ? Clips[static_cast<int32>(Pose.Layers[1].Clip)] : nullptr;
		if (!Main)
		{
			Output.ResetToRefPose();
			return true;
		}
		Sample(*Main, Pose.Layers[0], Output);
		if (Old)
		{
			FPoseContext Second(Output);
			Sample(*Old, Pose.Layers[1], Second);
			FAnimationPoseData First(Output);
			const FAnimationPoseData Other(Second);
			FAnimationRuntime::BlendTwoPosesTogetherInPlace(First, Other, static_cast<float>(Pose.Layers[0].Weight));
		}
		return true;
	}

private:
	void Sample(const UAnimSequence& Clip, const Ceniza::FGuardianClipLayer& Layer, FPoseContext& Into) const
	{
		const double Length = Clip.GetPlayLength();
		double Time = Layer.Time + TimeOffset;
		Time = Layer.bLooping && Length > 0.0 ? FMath::Fmod(Time + Length, Length) : FMath::Clamp(Time, 0.0, Length);
		const FAnimExtractContext Context(Time, false, FDeltaTimeRecord(), Layer.bLooping);
		Into.ResetToRefPose();
		FAnimationPoseData Data(Into);
		Clip.GetAnimationPose(Data, Context);
	}

	Ceniza::FGuardianPose Pose;
	double TimeOffset = 0.0;
	/** Raw pointers: the instance owns the clips (UPROPERTY) and outlives the evaluation. */
	const UAnimSequence* Clips[Ceniza::GuardianClipCount] = {};
};

UCenizaGuardianAnimInstance::UCenizaGuardianAnimInstance()
{
	// No root motion: the logic moves the body, the clips only pose it.
	RootMotionMode = ERootMotionMode::NoRootMotionExtraction;
	bUseMultiThreadedAnimationUpdate = false;
}

void UCenizaGuardianAnimInstance::SetClips(const TArray<UAnimSequence*>& InClips)
{
	Clips.Reset();
	for (UAnimSequence* Clip : InClips)
	{
		Clips.Add(Clip);
	}
}

UAnimSequence* UCenizaGuardianAnimInstance::GetClip(Ceniza::EGuardianClip Clip) const
{
	const int32 Index = static_cast<int32>(Clip);
	return Clips.IsValidIndex(Index) ? Clips[Index].Get() : nullptr;
}

void UCenizaGuardianAnimInstance::SetFrame(const Ceniza::FGuardianPose& InPose, double Alpha)
{
	Pose = InPose;
	TimeOffset = (FMath::Clamp(Alpha, 0.0, 1.0) - 1.0) * Ceniza::FixedStepSeconds;
}

FAnimInstanceProxy* UCenizaGuardianAnimInstance::CreateAnimInstanceProxy()
{
	return new FCenizaGuardianAnimProxy(this);
}

void UCenizaGuardianAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete static_cast<FCenizaGuardianAnimProxy*>(InProxy);
}
