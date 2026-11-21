#include "CenizaEnemyAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "CenizaFixedStep.h"

namespace
{
	/** Time to sample a clip at: the layer's time plus the offset, wrapped for a clip that repeats and held at the end otherwise. */
	double EnemySampleTime(double Time, double Offset, double Length, bool bLooping)
	{
		const double Wanted = Time + Offset;
		if (!(Length > 0.0))
		{
			return 0.0;
		}
		if (bLooping)
		{
			const double Wrapped = FMath::Fmod(Wanted, Length);
			return Wrapped < 0.0 ? Wrapped + Length : Wrapped;
		}
		return FMath::Clamp(Wanted, 0.0, Length);
	}
} // namespace

/** Samples and blends the layers of the enemy's pose. It keeps its own copy of what the game thread gave the instance. */
struct FCenizaEnemyAnimProxy : public FAnimInstanceProxy
{
	FCenizaEnemyAnimProxy(UAnimInstance* InInstance) : FAnimInstanceProxy(InInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
		if (const UCenizaEnemyAnimInstance* Instance = Cast<UCenizaEnemyAnimInstance>(InAnimInstance))
		{
			Pose = Instance->GetPose();
			TimeOffset = Instance->GetTimeOffset();
			for (int32 Index = 0; Index < Ceniza::EnemyClipCount; ++Index)
			{
				Clips[Index] = Instance->GetClip(static_cast<Ceniza::EEnemyClip>(Index));
			}
		}
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		// The layers that have a clip; the weight of a layer without one goes to the other.
		int32 Used[2];
		int32 UsedCount = 0;
		for (int32 Index = 0; Index < Pose.Count && UsedCount < 2; ++Index)
		{
			if (Clips[static_cast<int32>(Pose.Layers[Index].Clip)])
			{
				Used[UsedCount++] = Index;
			}
		}
		if (UsedCount == 0)
		{
			Output.ResetToRefPose();
			return true;
		}

		Sample(Pose.Layers[Used[0]], Output);
		if (UsedCount > 1)
		{
			FPoseContext Second(Output);
			Sample(Pose.Layers[Used[1]], Second);
			const double Total = Pose.Layers[Used[0]].Weight + Pose.Layers[Used[1]].Weight;
			const float WeightOfFirst = Total > 0.0 ? static_cast<float>(Pose.Layers[Used[0]].Weight / Total) : 1.0f;
			FAnimationPoseData First(Output);
			const FAnimationPoseData Other(Second);
			FAnimationRuntime::BlendTwoPosesTogetherInPlace(First, Other, WeightOfFirst);
		}
		return true;
	}

private:
	void Sample(const Ceniza::FEnemyAnimLayer& Layer, FPoseContext& Into) const
	{
		const UAnimSequence* Clip = Clips[static_cast<int32>(Layer.Clip)];
		const double Time = EnemySampleTime(Layer.Time, TimeOffset, Clip->GetPlayLength(), Layer.bLooping);
		const FAnimExtractContext Context(Time, false, FDeltaTimeRecord(), Layer.bLooping);
		Into.ResetToRefPose();
		FAnimationPoseData Data(Into);
		Clip->GetAnimationPose(Data, Context);
	}

	Ceniza::FEnemyAnimPose Pose;
	double TimeOffset = 0.0;
	/** Raw pointers: the instance owns the clips (UPROPERTY) and outlives the evaluation. */
	const UAnimSequence* Clips[Ceniza::EnemyClipCount] = {};
};

UCenizaEnemyAnimInstance::UCenizaEnemyAnimInstance()
{
	// No root motion: the logic moves the enemy, the clips only pose the bones.
	RootMotionMode = ERootMotionMode::NoRootMotionExtraction;
	bUseMultiThreadedAnimationUpdate = false;
}

void UCenizaEnemyAnimInstance::SetClips(const TArray<UAnimSequence*>& InClips)
{
	Clips.Reset();
	for (UAnimSequence* Clip : InClips)
	{
		Clips.Add(Clip);
	}
}

UAnimSequence* UCenizaEnemyAnimInstance::GetClip(Ceniza::EEnemyClip Clip) const
{
	const int32 Index = static_cast<int32>(Clip);
	return Clips.IsValidIndex(Index) ? Clips[Index].Get() : nullptr;
}

void UCenizaEnemyAnimInstance::ReadClipLengths(Ceniza::FEnemyAnimParams& Params) const
{
	for (int32 Index = 0; Index < Ceniza::EnemyClipCount; ++Index)
	{
		const UAnimSequence* Clip = GetClip(static_cast<Ceniza::EEnemyClip>(Index));
		Params.ClipLength[Index] = Clip ? static_cast<double>(Clip->GetPlayLength()) : 0.0;
	}
}

void UCenizaEnemyAnimInstance::SetFrame(const Ceniza::FEnemyAnimPose& InPose, double Alpha)
{
	Pose = InPose;
	TimeOffset = (FMath::Clamp(Alpha, 0.0, 1.0) - 1.0) * Ceniza::FixedStepSeconds;
}

FAnimInstanceProxy* UCenizaEnemyAnimInstance::CreateAnimInstanceProxy()
{
	return new FCenizaEnemyAnimProxy(this);
}

void UCenizaEnemyAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete static_cast<FCenizaEnemyAnimProxy*>(InProxy);
}
