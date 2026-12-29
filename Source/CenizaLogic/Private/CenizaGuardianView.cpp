#include "CenizaGuardianView.h"

namespace Ceniza
{
	namespace
	{
		double Share(double Time, double Length)
		{
			return Length > 0.0 ? FMath::Clamp(Time / Length, 0.0, 1.0) : 1.0;
		}

		bool IsAttacking(EGuardianPhase Phase)
		{
			return Phase == EGuardianPhase::Windup || Phase == EGuardianPhase::Strike || Phase == EGuardianPhase::Recover;
		}

		EGuardianClip ClipOfAttack(EGuardianAttack Attack)
		{
			switch (Attack)
			{
				case EGuardianAttack::Spikes:
					return EGuardianClip::Spikes;
				case EGuardianAttack::Shards:
					return EGuardianClip::Shards;
				default:
					return EGuardianClip::Sweep;
			}
		}

		const FGuardianClipMarks& MarksOf(const FGuardianViewParams& View, EGuardianAttack Attack)
		{
			switch (Attack)
			{
				case EGuardianAttack::Spikes:
					return View.Spikes;
				case EGuardianAttack::Shards:
					return View.Shards;
				default:
					return View.Sweep;
			}
		}

		/** A wound shows between attacks: it never cuts a warning, nor the armour falling apart. */
		bool CanFlinch(const FGuardian& Guardian, const FGuardianViewParams& View)
		{
			return Guardian.GetPhase() == EGuardianPhase::Stalk ||
				   (Guardian.GetPhase() == EGuardianPhase::Stagger && Guardian.GetPhaseTime() >= View.ArmorHideAt);
		}

		bool IsLoopingGuardianClip(EGuardianClip Clip)
		{
			return Clip == EGuardianClip::Idle || Clip == EGuardianClip::Move;
		}
	} // namespace

	double GuardianAttackTime(
		EGuardianPhase Phase, double Seconds, const FGuardianTiming& Timing, const FGuardianClipMarks& Marks, double ClipLength)
	{
		const double Impact = FMath::Clamp(Marks.Impact, 0.0, FMath::Max(ClipLength, 0.0));
		const double End = FMath::Clamp(Marks.ActiveEnd, Impact, FMath::Max(ClipLength, Impact));
		switch (Phase)
		{
			case EGuardianPhase::Windup:
				return Share(Seconds, Timing.Windup) * Impact;
			case EGuardianPhase::Strike:
				return Impact + Share(Seconds, Timing.Active) * (End - Impact);
			case EGuardianPhase::Recover:
				return End + Share(Seconds, Timing.Recover) * FMath::Max(ClipLength - End, 0.0);
			default:
				return 0.0;
		}
	}

	double FGuardianAnimator::LengthOf(EGuardianClip Clip) const
	{
		return FMath::Max(Lengths.Seconds[static_cast<int32>(Clip)], 0.0);
	}

	FGuardianClipLayer FGuardianAnimator::Wanted(const FGuardian& Guardian, bool& bOwnClock) const
	{
		const FGuardianParams& Params = Guardian.GetParams();
		const EGuardianPhase Phase = Guardian.GetPhase();
		const double Time = Guardian.GetPhaseTime();
		FGuardianClipLayer Layer;
		bOwnClock = false;
		const auto Whole = [this, &Layer](EGuardianClip Clip, double Seconds, double Length)
		{
			Layer.Clip = Clip;
			Layer.Time = Share(Seconds, Length) * LengthOf(Clip);
		};
		if (HurtTime >= 0.0)
		{
			Layer.Clip = EGuardianClip::Hurt;
			Layer.Time = HurtTime;
			return Layer;
		}
		if (IsAttacking(Phase))
		{
			const EGuardianAttack Attack = Guardian.GetAttack();
			Layer.Clip = ClipOfAttack(Attack);
			Layer.Time = GuardianAttackTime(Phase, Time, Params.TimingOf(Attack), MarksOf(View, Attack), LengthOf(Layer.Clip));
			return Layer;
		}
		switch (Phase)
		{
			case EGuardianPhase::Awakening:
				Whole(EGuardianClip::Awaken, Time, Params.Awaken);
				break;
			case EGuardianPhase::Stalk:
			{
				const bool bMoving = !Guardian.GetPosition().Equals(Guardian.GetPreviousPosition(), UE_DOUBLE_KINDA_SMALL_NUMBER);
				Layer.Clip = bMoving ? EGuardianClip::Move : EGuardianClip::Idle;
				Layer.bLooping = true;
				bOwnClock = true;
				break;
			}
			case EGuardianPhase::Shielding:
				Whole(EGuardianClip::Shield, Time, Params.Shielding);
				break;
			case EGuardianPhase::Stagger:
				Whole(EGuardianClip::Stagger, Time, Guardian.GetStaggerTime());
				break;
			case EGuardianPhase::Dying:
				Whole(EGuardianClip::Defeat, Time, Params.Dissolve);
				break;
			case EGuardianPhase::Defeated:
				Whole(EGuardianClip::Defeat, 1.0, 1.0);
				break;
			default:
				// Asleep: the first frame of waking up, held.
				Layer.Clip = EGuardianClip::Awaken;
				break;
		}
		return Layer;
	}

	void FGuardianAnimator::Reset(const FGuardianViewParams& InView, const FGuardianClipLengths& InLengths, const FGuardian& Guardian)
	{
		View = InView;
		Lengths = InLengths;
		Clock = 0.0;
		HurtTime = -1.0;
		LastHealth = Guardian.GetHealth();
		FadeElapsed = View.ClipFade;
		bool bOwnClock = false;
		Pose = FGuardianPose();
		Pose.Layers[0] = Wanted(Guardian, bOwnClock);
	}

	void FGuardianAnimator::Step(double Dt, const FGuardian& Guardian)
	{
		if (!(Dt > 0.0) || !FMath::IsFinite(Dt))
		{
			return;
		}
		if (HurtTime >= 0.0)
		{
			HurtTime += Dt;
			if (HurtTime >= LengthOf(EGuardianClip::Hurt))
			{
				HurtTime = -1.0;
			}
		}
		if (!CanFlinch(Guardian, View))
		{
			HurtTime = -1.0;
		}
		else if (Guardian.GetHealth() < LastHealth)
		{
			HurtTime = 0.0;
		}
		LastHealth = Guardian.GetHealth();

		bool bOwnClock = false;
		FGuardianClipLayer Next = Wanted(Guardian, bOwnClock);
		const FGuardianClipLayer Current = Pose.Layers[0];
		const bool bChanged = Next.Clip != Current.Clip;
		if (bOwnClock)
		{
			const double Length = LengthOf(Next.Clip);
			// Coming faster than its walk (from afar), the walk plays faster too, so the feet do not slide.
			double Rate = 1.0;
			const FGuardianParams& Params = Guardian.GetParams();
			if (Next.Clip == EGuardianClip::Move && Params.Speed > 0.0)
			{
				const double Moved = FVector2D::Distance(Guardian.GetPosition(), Guardian.GetPreviousPosition());
				Rate = FMath::Clamp(Moved / (Params.Speed * Dt), 1.0, FMath::Max(Params.FarSpeed / Params.Speed, 1.0));
			}
			Clock = bChanged ? 0.0 : Clock + Dt * Rate;
			Next.Time = Length > 0.0 ? FMath::Fmod(Clock, Length) : 0.0;
		}
		if (bChanged)
		{
			// The one it replaces stays where it was and fades out.
			Pose.Layers[1] = Current;
			FadeElapsed = 0.0;
		}
		FadeElapsed += Dt;
		const double Weight = Share(FadeElapsed, View.ClipFade);
		Pose.Layers[0] = Next;
		Pose.Layers[0].Weight = Weight;
		Pose.Count = Weight < 1.0 ? 2 : 1;
		Pose.Layers[1].Weight = 1.0 - Weight;
	}

	double GuardianCoreGlow(const FGuardian& Guardian, const FGuardianViewParams& View)
	{
		const double Time = Guardian.GetPhaseTime();
		switch (Guardian.GetPhase())
		{
			case EGuardianPhase::Dormant:
				return View.GlowAsleep;
			case EGuardianPhase::Awakening:
				return FMath::Lerp(View.GlowAsleep, 1.0, Share(Time, Guardian.GetParams().Awaken));
			case EGuardianPhase::Dying:
				return FMath::Lerp(1.0, View.GlowDying, Share(Time - View.DimFrom, View.DimTo - View.DimFrom));
			case EGuardianPhase::Defeated:
				return View.GlowDying;
			default:
				return Guardian.IsArmored() ? View.GlowArmored : 1.0;
		}
	}

	double GuardianDissolve(const FGuardian& Guardian, const FGuardianViewParams& View)
	{
		if (Guardian.GetPhase() == EGuardianPhase::Defeated)
		{
			return 1.0;
		}
		if (Guardian.GetPhase() != EGuardianPhase::Dying)
		{
			return 0.0;
		}
		return Share(Guardian.GetPhaseTime() - View.FadeFrom, Guardian.GetParams().Dissolve - View.FadeFrom);
	}

	bool IsGuardianArmorShown(const FGuardian& Guardian, const FGuardianViewParams& View)
	{
		return Guardian.IsArmored() || (Guardian.GetPhase() == EGuardianPhase::Stagger && Guardian.GetPhaseTime() < View.ArmorHideAt);
	}

	double GuardianSpikeRise(const FGuardian& Guardian, const FGuardianViewParams& View, bool bGentle)
	{
		if (Guardian.GetSpikes().IsEmpty())
		{
			return 0.0;
		}
		const FGuardianTiming& Timing = Guardian.GetParams().TimingOf(EGuardianAttack::Spikes);
		const double Time = Guardian.GetPhaseTime();
		if (Guardian.GetPhase() == EGuardianPhase::Strike)
		{
			return bGentle ? FMath::SmoothStep(0.0, 1.0, Share(Time, Timing.Active)) : Share(Time, View.SpikeRise);
		}
		if (Guardian.GetPhase() == EGuardianPhase::Recover)
		{
			return Share(Timing.Recover - Time, View.SpikeSink);
		}
		return 0.0;
	}

	FGuardianMark GetGuardianMark(const FGuardian& Guardian, const FGuardianViewParams& View)
	{
		FGuardianMark Mark;
		const double Time = Guardian.GetPhaseTime();
		switch (Guardian.GetPhase())
		{
			case EGuardianPhase::Windup:
				Mark.bShown = true;
				Mark.Progress = Guardian.GetWindupProgress();
				Mark.Opacity = Share(Time, View.MarkFadeIn);
				break;
			case EGuardianPhase::Strike:
				Mark.bShown = true;
				Mark.bActive = true;
				Mark.Progress = 1.0;
				Mark.Opacity = 1.0;
				break;
			case EGuardianPhase::Recover:
				Mark.bShown = Time < View.MarkFadeOut;
				Mark.Progress = 1.0;
				Mark.Opacity = 1.0 - Share(Time, View.MarkFadeOut);
				break;
			default:
				break;
		}
		return Mark;
	}

	bool UpdateGuardianBodyHide(FGuardianBodyHide& State, const FVector& CameraFromFeet, double Dt, const FGuardianViewParams& View)
	{
		State.Since += FMath::Max(Dt, 0.0);
		const double Radius = State.bHidden ? View.CameraShowRadius : View.CameraHideRadius;
		const bool bInside = CameraFromFeet.Size2D() < Radius && CameraFromFeet.Z < View.CameraHideHeight;
		if (bInside != State.bHidden && State.Since >= View.CameraHideHold)
		{
			State.bHidden = bInside;
			State.Since = 0.0;
		}
		return State.bHidden;
	}

	double GuardianShardHeight(double Travelled, const FGuardianViewParams& View)
	{
		return FMath::Lerp(View.ShardLaunchHeight, View.ShardHeight, FMath::SmoothStep(0.0, 1.0, Share(Travelled, View.ShardDrop)));
	}
} // namespace Ceniza
