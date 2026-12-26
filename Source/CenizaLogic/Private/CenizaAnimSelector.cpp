#include "CenizaAnimSelector.h"

namespace Ceniza
{
	namespace AnimSelectorDetail
	{
		/** Tolerance when comparing times built by adding many 1/60 s steps. */
		constexpr double TimeEpsilon = 1e-9;

		bool IsLoopingClip(EAnimClip Clip)
		{
			return Clip == EAnimClip::Idle || Clip == EAnimClip::Walk || Clip == EAnimClip::Run;
		}

		/** Finite and not negative; anything else counts as 0. */
		double SafeTime(double Time)
		{
			return FMath::IsFinite(Time) && Time > 0.0 ? Time : 0.0;
		}

		double Saturate(double Value)
		{
			return FMath::Clamp(Value, 0.0, 1.0);
		}

		/** Index (0 or 1) of the layer with the larger weight; the first one on a tie. */
		int32 DominantLayer(const FAnimLayer* Layers, int32 Count)
		{
			return Count > 1 && Layers[1].Weight > Layers[0].Weight ? 1 : 0;
		}
	} // namespace AnimSelectorDetail

	FAnimInput MakeAnimInput(const FPlayerMotion& Motion, bool bGrounded, bool bHurt, double HurtTime)
	{
		FAnimInput Input;
		Input.Speed = Motion.GetVelocity().Size();
		Input.bGrounded = bGrounded;
		const FDodge& Dodge = Motion.GetDodge();
		Input.bDodging = Dodge.IsDodging();
		Input.DodgeTime = Dodge.GetTime();
		const FCombo& Combo = Motion.GetCombo();
		Input.bAttacking = Combo.IsAttacking();
		Input.AttackStep = Combo.GetStepIndex();
		Input.AttackTime = Combo.GetTime();
		Input.bHurt = bHurt;
		Input.HurtTime = HurtTime;
		return Input;
	}

	void FAnimSelector::Reset()
	{
		*this = FAnimSelector();
	}

	FAnimSelector::EState FAnimSelector::ChooseState(const FAnimInput& Input)
	{
		if (Input.bDefeated)
		{
			return EState::Defeated;
		}
		if (Input.bHurt)
		{
			return EState::Hurt;
		}
		if (Input.bDashing)
		{
			return EState::Air;
		}
		if (Input.bDodging)
		{
			return EState::Dodge;
		}
		if (Input.bAttacking)
		{
			return static_cast<EState>(static_cast<int32>(EState::Attack1) + FMath::Clamp(Input.AttackStep, 0, ComboStepCount - 1));
		}
		return Input.bGrounded ? EState::Locomotion : EState::Air;
	}

	EAnimClip FAnimSelector::ClipOfState(EState Which)
	{
		switch (Which)
		{
			case EState::Dodge:
				return EAnimClip::Dodge;
			case EState::Attack1:
				return EAnimClip::Attack1;
			case EState::Attack2:
				return EAnimClip::Attack2;
			case EState::Attack3:
				return EAnimClip::Attack3;
			case EState::Hurt:
				return EAnimClip::Hurt;
			case EState::Defeated:
				return EAnimClip::Fall;
			case EState::Air:
				return EAnimClip::Air;
			case EState::Locomotion:
			default:
				return EAnimClip::Idle;
		}
	}

	double FAnimSelector::ActionTime(EState Which, const FAnimInput& Input)
	{
		switch (Which)
		{
			case EState::Dodge:
				return AnimSelectorDetail::SafeTime(Input.DodgeTime);
			case EState::Attack1:
			case EState::Attack2:
			case EState::Attack3:
				return AnimSelectorDetail::SafeTime(Input.AttackTime);
			case EState::Hurt:
				return AnimSelectorDetail::SafeTime(Input.HurtTime);
			case EState::Defeated:
				return AnimSelectorDetail::SafeTime(Input.DefeatTime);
			default:
				return 0.0;
		}
	}

	double FAnimSelector::ClipTime(EAnimClip Clip, double Time, const FAnimParams& Params) const
	{
		const double Length = Params.ClipLength[static_cast<int32>(Clip)];
		if (!(Length > 0.0))
		{
			return 0.0;
		}
		const double Safe = AnimSelectorDetail::SafeTime(Time);
		return AnimSelectorDetail::IsLoopingClip(Clip) ? FMath::Fmod(Safe, Length) : FMath::Min(Safe, Length);
	}

	double FAnimSelector::AirClipTime(double Time, const FAnimParams& Params)
	{
		const double Loop = Params.AirLoopTo - Params.AirLoopFrom;
		const double Safe = AnimSelectorDetail::SafeTime(Time);
		return Loop > 0.0 && Safe >= Params.AirLoopTo ? Params.AirLoopFrom + FMath::Fmod(Safe - Params.AirLoopFrom, Loop) : Safe;
	}

	void FAnimSelector::BeginTransition(EState Next, const FAnimInput& Input, const FAnimParams& Params)
	{
		if (Pose.Count > 0)
		{
			// Only one clip of the pose before the change keeps playing: the one that weighed most.
			const FAnimLayer& Main = Pose.Layers[AnimSelectorDetail::DominantLayer(Pose.Layers, Pose.Count)];
			Outgoing.Clip = Main.Clip;
			Outgoing.Time = Main.Time;
			Outgoing.bLooping = Main.bLooping;
		}
		if (State == EState::Air && Next == EState::Locomotion)
		{
			// The air pose has the right leg forward: the run goes on from that half of its cycle.
			GaitPhase = 0.5;
		}
		State = Next;
		if (Next == EState::Air)
		{
			AirTime = 0.0;
		}
		MixRamp = 0.0;
		bFading = Pose.Count > 0;
		FadeElapsed = 0.0;
		FadeWeight = 0.0;
		// The Dash is quick: it comes in like an action. A plain fall comes in like the walk.
		const bool bSoft = Next == EState::Locomotion || (Next == EState::Air && !Input.bDashing);
		FadeDuration = bSoft ? Params.BlendLocomotion : Params.BlendAction;
	}

	int32 FAnimSelector::LocomotionMix(double Speed, const FAnimParams& Params, FAnimLayer* Out) const
	{
		using namespace AnimSelectorDetail;
		const double Walk = Params.WalkSpeed;
		const double Run = Params.RunSpeed;
		const double Safe = SafeTime(Speed);

		EAnimClip Low = EAnimClip::Idle;
		EAnimClip High = EAnimClip::Walk;
		double Mix = 0.0;
		if (Safe >= Walk && !(Run > Walk))
		{
			// No running speed above the walking one in the data: everything from walking up is Run.
			Low = EAnimClip::Run;
			High = EAnimClip::Run;
		}
		else if (Safe < Walk)
		{
			// Below a tenth of the walking speed the character stands still.
			const double Still = IdleSpeedFraction * Walk;
			Mix = Saturate((Safe - Still) / FMath::Max(Walk - Still, TimeEpsilon));
		}
		else
		{
			Low = EAnimClip::Walk;
			High = EAnimClip::Run;
			Mix = Saturate((Safe - Walk) / (Run - Walk));
		}

		int32 Count = 0;
		const auto Add = [&](EAnimClip Clip, double Weight)
		{
			FAnimLayer& Layer = Out[Count++];
			Layer.Clip = Clip;
			Layer.Weight = Weight;
			Layer.bLooping = true;
			Layer.Time = Clip == EAnimClip::Idle ? ClipTime(Clip, IdleTime, Params)
												 : GaitPhase * FMath::Max(Params.ClipLength[static_cast<int32>(Clip)], 0.0);
		};
		if (Low == High || Mix <= 0.0)
		{
			Add(Low, 1.0);
		}
		else if (Mix >= 1.0)
		{
			Add(High, 1.0);
		}
		else
		{
			Add(Low, 1.0 - Mix);
			Add(High, Mix);
		}
		return Count;
	}

	void FAnimSelector::AdvanceClocks(const FAnimInput& Input, const FAnimParams& Params, double Dt)
	{
		using namespace AnimSelectorDetail;
		IdleTime = ClipTime(EAnimClip::Idle, IdleTime + Dt, Params);
		if (State == EState::Air)
		{
			AirTime = AirClipTime(AirTime + Dt, Params);
		}

		// Walk and Run share the phase; its speed is the cadence of the one that weighs more at the current speed.
		const double WalkLength = Params.ClipLength[static_cast<int32>(EAnimClip::Walk)];
		const double RunLength = Params.ClipLength[static_cast<int32>(EAnimClip::Run)];
		const double WalkRate = WalkLength > 0.0 ? 1.0 / WalkLength : 0.0;
		const double RunRate = RunLength > 0.0 ? 1.0 / RunLength : WalkRate;
		const double ToRun = Params.RunSpeed > Params.WalkSpeed
								 ? Saturate((SafeTime(Input.Speed) - Params.WalkSpeed) / (Params.RunSpeed - Params.WalkSpeed))
								 : 0.0;
		GaitPhase += Dt * FMath::Lerp(WalkRate, RunRate, ToRun);
		GaitPhase -= FMath::FloorToDouble(GaitPhase);

		if (bFading)
		{
			Outgoing.Time = ClipTime(Outgoing.Clip, Outgoing.Time + Dt, Params);
		}
	}

	void FAnimSelector::BuildPose(const FAnimInput& Input, const FAnimParams& Params)
	{
		using namespace AnimSelectorDetail;
		FAnimLayer Wanted[MaxAnimLayers];
		int32 WantedCount = 1;
		if (State == EState::Locomotion)
		{
			WantedCount = LocomotionMix(Input.Speed, Params, Wanted);
		}
		else
		{
			const EAnimClip Clip = ClipOfState(State);
			Wanted[0].Clip = Clip;
			Wanted[0].Weight = 1.0;
			Wanted[0].bLooping = IsLoopingClip(Clip);
			if (State == EState::Air)
			{
				Wanted[0].Time = ClipTime(Clip, AirTime, Params);
			}
			else
			{
				Wanted[0].Time = ClipTime(Clip, ActionTime(State, Input), Params);
			}
		}

		FAnimPose Next;
		if (!bFading)
		{
			Next.Count = WantedCount;
			Next.Layers[0] = Wanted[0];
			if (WantedCount > 1)
			{
				Next.Layers[1] = Wanted[1];
				if (MixRamp < 1.0)
				{
					// Coming back from a fade: the second clip of the mix grows into the pose.
					const int32 Minor = 1 - DominantLayer(Wanted, WantedCount);
					Next.Layers[Minor].Weight = Wanted[Minor].Weight * MixRamp;
					Next.Layers[1 - Minor].Weight = 1.0 - Next.Layers[Minor].Weight;
				}
			}
		}
		else
		{
			// Two clips: what was playing, fading out, and the main clip of what comes, fading in.
			const FAnimLayer& Main = Wanted[DominantLayer(Wanted, WantedCount)];
			Next.Count = 2;
			Next.Layers[0].Clip = Outgoing.Clip;
			Next.Layers[0].Time = Outgoing.Time;
			Next.Layers[0].bLooping = Outgoing.bLooping;
			Next.Layers[0].Weight = 1.0 - FadeWeight;
			Next.Layers[1] = Main;
			Next.Layers[1].Weight = FadeWeight;
		}
		Pose = Next;
	}

	void FAnimSelector::BuildUpper(const FAnimInput& Input, const FAnimParams& Params, double Dt)
	{
		using namespace AnimSelectorDetail;
		const double Length = Params.ClipLength[static_cast<int32>(EAnimClip::Pulse)];
		const double Time = Input.PulseTime;
		if (Time < LastPulseTime)
		{
			bPulseCut = false;
		}
		LastPulseTime = Time;
		bPulseCut |= Input.bDashing;
		// A swing begun after the shot takes the arms back.
		const bool bSwingAfter = Input.bAttacking && Input.AttackTime < Time;
		if (!(Time >= 0.0) || !(Time < Length) || Input.bHurt || Input.bDefeated || Input.bDodging || bPulseCut || bSwingAfter)
		{
			return;
		}
		// The logic fires at once, so the gesture is already well in on its first step.
		const double In = Params.PulseFadeIn > 0.0 ? Saturate((Time + Dt) / Params.PulseFadeIn) : 1.0;
		const double Out = Params.PulseFadeOut > 0.0 ? Saturate((Length - Time) / Params.PulseFadeOut) : 1.0;
		Pose.bUpper = true;
		Pose.Upper.Clip = EAnimClip::Pulse;
		Pose.Upper.Time = Time;
		Pose.Upper.Weight = FMath::Min(In, Out);
		Pose.Upper.bLooping = false;
	}

	const FAnimPose& FAnimSelector::Step(const FAnimInput& Input, const FAnimParams& Params, double Dt)
	{
		using namespace AnimSelectorDetail;
		const double SafeDt = SafeTime(Dt);
		const EState Wanted = ChooseState(Input);
		const double Time = ActionTime(Wanted, Input);

		// An action whose clock goes back (a new hit while hurt, a swing that starts again) is a new start: fade into it.
		const bool bRestart =
			Wanted == State && Wanted != EState::Locomotion && Wanted != EState::Air && Time < LastActionTime - TimeEpsilon;
		LastActionTime = Time;
		if (!bStarted)
		{
			bStarted = true;
			State = Wanted;
			MixRamp = 1.0;
			if (Wanted == EState::Air)
			{
				AirTime = 0.0;
			}
		}
		else if (Wanted != State || bRestart)
		{
			BeginTransition(Wanted, Input, Params);
		}

		if (bFading)
		{
			FadeElapsed += SafeDt;
			if (!(FadeDuration > 0.0) || FadeElapsed >= FadeDuration - TimeEpsilon)
			{
				bFading = false;
				FadeWeight = 1.0;
				if (!(Params.BlendLocomotion > 0.0))
				{
					MixRamp = 1.0;
				}
			}
			else
			{
				FadeWeight = FadeElapsed / FadeDuration;
			}
		}
		else if (MixRamp < 1.0)
		{
			MixRamp = Params.BlendLocomotion > 0.0 ? Saturate(MixRamp + SafeDt / Params.BlendLocomotion) : 1.0;
		}

		AdvanceClocks(Input, Params, SafeDt);
		BuildPose(Input, Params);
		BuildUpper(Input, Params, SafeDt);
		return Pose;
	}
} // namespace Ceniza
