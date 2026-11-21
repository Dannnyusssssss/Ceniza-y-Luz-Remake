#include "CenizaEnemyAnim.h"

namespace Ceniza
{
	bool IsEnemyClipLooping(EEnemyClip Clip)
	{
		return Clip == EEnemyClip::Idle || Clip == EEnemyClip::Move;
	}

	EEnemyClip SelectEnemyClip(EEnemyPhase Phase, bool bMoving, EEnemyClip Previous)
	{
		switch (Phase)
		{
			case EEnemyPhase::Spawning:
				return EEnemyClip::Spawn;
			case EEnemyPhase::Idle:
				return EEnemyClip::Idle;
			case EEnemyPhase::Chase:
			case EEnemyPhase::Circle:
				return bMoving ? EEnemyClip::Move : EEnemyClip::Idle;
			case EEnemyPhase::Windup:
				return EEnemyClip::Windup;
			case EEnemyPhase::Active:
			case EEnemyPhase::Recover:
				return EEnemyClip::Attack;
			case EEnemyPhase::Stagger:
				return EEnemyClip::Stagger;
			case EEnemyPhase::Dying:
			case EEnemyPhase::Dead:
				break;
		}
		return Previous;
	}

	void FEnemyAnimator::Reset(const FEnemyAnimParams& InParams, EEnemyClip Start)
	{
		Params = InParams;
		Pose = FEnemyAnimPose();
		Pose.Count = 1;
		Pose.Layers[0].Clip = Start;
		Pose.Layers[0].bLooping = IsEnemyClipLooping(Start);
	}

	double FEnemyAnimator::Advance(const FEnemyAnimLayer& Layer, double Dt) const
	{
		const double Length = Params.ClipLength[static_cast<int32>(Layer.Clip)];
		if (!(Length > 0.0))
		{
			return 0.0;
		}
		const double Time = Layer.Time + Dt;
		return Layer.bLooping ? FMath::Fmod(Time, Length) : FMath::Min(Time, Length);
	}

	void FEnemyAnimator::Step(double Dt, EEnemyPhase Phase, double MoveSpeed)
	{
		if (!(Dt > 0.0) || !FMath::IsFinite(Dt))
		{
			return;
		}
		const bool bMoving = MoveSpeed > Params.MoveThreshold;
		const EEnemyClip Wanted = SelectEnemyClip(Phase, bMoving, Pose.Layers[0].Clip);
		if (Wanted != Pose.Layers[0].Clip)
		{
			FEnemyAnimLayer Next;
			Next.Clip = Wanted;
			Next.bLooping = IsEnemyClipLooping(Wanted);
			if (Params.Fade > 0.0)
			{
				// The clip it replaces keeps playing underneath while the new one fades in (a fade already under way is dropped).
				Pose.Layers[1] = Pose.Layers[0];
				Next.Weight = 0.0;
				Pose.Count = 2;
			}
			else
			{
				Pose.Count = 1;
			}
			Pose.Layers[0] = Next;
		}

		Pose.Layers[0].Time = Advance(Pose.Layers[0], Dt);
		if (Pose.Count > 1)
		{
			Pose.Layers[1].Time = Advance(Pose.Layers[1], Dt);
			Pose.Layers[0].Weight = FMath::Min(Pose.Layers[0].Weight + Dt / Params.Fade, 1.0);
			Pose.Layers[1].Weight = 1.0 - Pose.Layers[0].Weight;
			if (Pose.Layers[0].Weight >= 1.0)
			{
				Pose.Count = 1;
			}
		}
	}
} // namespace Ceniza
