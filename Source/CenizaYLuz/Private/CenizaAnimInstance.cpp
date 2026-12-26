#include "CenizaAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "CenizaFixedStep.h"

namespace
{
	/** The gesture of the Pulse moves this bone and its children (art: A_Pulse). */
	const FName UpperRootBone(TEXT("spine_01"));

	/** Time to sample a clip at: the layer's time plus the offset, wrapped for a clip that repeats and held at the end otherwise. */
	double AnimInstanceSampleTime(double Time, double Offset, double Length, bool bLooping)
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

/** Samples and blends the layers of the selector's pose. It keeps its own copy of what the game thread gave the instance. */
struct FCenizaAnimProxy : public FAnimInstanceProxy
{
	FCenizaAnimProxy(UAnimInstance* InInstance) : FAnimInstanceProxy(InInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
		if (const UCenizaAnimInstance* Instance = Cast<UCenizaAnimInstance>(InAnimInstance))
		{
			Pose = Instance->GetPose();
			TimeOffset = Instance->GetTimeOffset();
			for (int32 Index = 0; Index < Ceniza::AnimClipCount; ++Index)
			{
				Clips[Index] = Instance->GetClip(static_cast<Ceniza::EAnimClip>(Index));
			}
		}
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		// The layers that have a clip; the weights of the others go to the rest.
		int32 Used[Ceniza::MaxAnimLayers];
		int32 UsedCount = 0;
		for (int32 Index = 0; Index < Pose.Count; ++Index)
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
		if (Pose.bUpper && Clips[static_cast<int32>(Pose.Upper.Clip)])
		{
			BlendUpper(Output);
		}
		return true;
	}

private:
	/** The gesture over the trunk and all that hangs from it; the legs keep what they were doing. */
	void BlendUpper(FPoseContext& Output) const
	{
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		const int32 RootIndex = Bones.GetPoseBoneIndexForBoneName(UpperRootBone);
		const FCompactPoseBoneIndex Root =
			RootIndex != INDEX_NONE ? Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(RootIndex)) : FCompactPoseBoneIndex(INDEX_NONE);
		if (Root == INDEX_NONE)
		{
			return;
		}
		FPoseContext Gesture(Output);
		Sample(Pose.Upper, Gesture);
		const float Weight = static_cast<float>(FMath::Clamp(Pose.Upper.Weight, 0.0, 1.0));
		// Parents come before their children, so one pass marks the whole branch.
		TArray<bool, TInlineAllocator<128>> InBranch;
		InBranch.SetNumZeroed(Output.Pose.GetNumBones());
		for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
		{
			const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Bone);
			InBranch[Bone.GetInt()] = Bone == Root || (Parent != INDEX_NONE && InBranch[Parent.GetInt()]);
			if (InBranch[Bone.GetInt()])
			{
				FTransform Blended = Output.Pose[Bone];
				Blended.BlendWith(Gesture.Pose[Bone], Weight);
				Output.Pose[Bone] = Blended;
			}
		}
	}

	void Sample(const Ceniza::FAnimLayer& Layer, FPoseContext& Into) const
	{
		const UAnimSequence* Clip = Clips[static_cast<int32>(Layer.Clip)];
		const double Time = AnimInstanceSampleTime(Layer.Time, TimeOffset, Clip->GetPlayLength(), Layer.bLooping);
		const FAnimExtractContext Context(Time, false, FDeltaTimeRecord(), Layer.bLooping);
		Into.ResetToRefPose();
		FAnimationPoseData Data(Into);
		Clip->GetAnimationPose(Data, Context);
	}

	Ceniza::FAnimPose Pose;
	double TimeOffset = 0.0;
	/** Raw pointers: the instance owns the clips (UPROPERTY) and outlives the evaluation. */
	const UAnimSequence* Clips[Ceniza::AnimClipCount] = {};
};

UCenizaAnimInstance::UCenizaAnimInstance()
{
	// No root motion: the logic moves the character, the clips only pose the bones.
	RootMotionMode = ERootMotionMode::NoRootMotionExtraction;
	bUseMultiThreadedAnimationUpdate = false;
}

void UCenizaAnimInstance::SetClips(const TArray<UAnimSequence*>& InClips)
{
	Clips.Reset();
	for (UAnimSequence* Clip : InClips)
	{
		Clips.Add(Clip);
	}
}

UAnimSequence* UCenizaAnimInstance::GetClip(Ceniza::EAnimClip Clip) const
{
	const int32 Index = static_cast<int32>(Clip);
	return Clips.IsValidIndex(Index) ? Clips[Index].Get() : nullptr;
}

void UCenizaAnimInstance::ReadClipLengths(Ceniza::FAnimParams& Params) const
{
	for (int32 Index = 0; Index < Ceniza::AnimClipCount; ++Index)
	{
		const UAnimSequence* Clip = GetClip(static_cast<Ceniza::EAnimClip>(Index));
		Params.ClipLength[Index] = Clip ? static_cast<double>(Clip->GetPlayLength()) : 0.0;
	}
}

void UCenizaAnimInstance::SetFrame(const Ceniza::FAnimPose& InPose, double Alpha)
{
	Pose = InPose;
	TimeOffset = (FMath::Clamp(Alpha, 0.0, 1.0) - 1.0) * Ceniza::FixedStepSeconds;
}

FAnimInstanceProxy* UCenizaAnimInstance::CreateAnimInstanceProxy()
{
	return new FCenizaAnimProxy(this);
}

void UCenizaAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete static_cast<FCenizaAnimProxy*>(InProxy);
}
