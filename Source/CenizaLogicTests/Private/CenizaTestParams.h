#pragma once

#include "CenizaAnimSelector.h"
#include "CenizaCamera.h"
#include "CenizaFace.h"
#include "CenizaPlayerMotion.h"

/** Fixed numbers for the logic tests. They are test data on purpose: the tests must not change when the balance data does. */
namespace CenizaTest
{
	inline Ceniza::FMovementParams MovementParams()
	{
		Ceniza::FMovementParams P;
		P.WalkSpeed = 240.0;
		P.RunSpeed = 600.0;
		P.Acceleration = 4500.0;
		P.Deceleration = 6000.0;
		P.TurnRate = 14.0;
		return P;
	}

	inline Ceniza::FDodgeParams DodgeParams()
	{
		Ceniza::FDodgeParams P;
		P.Duration = 0.42;
		P.StartSpeed = 1100.0;
		P.EndSpeed = 300.0;
		P.InvulnerableFrom = 0.04;
		P.InvulnerableTo = 0.32;
		P.Cooldown = 0.3;
		return P;
	}

	inline Ceniza::FComboParams ComboParams()
	{
		Ceniza::FComboParams P;
		const double Duration[3] = {0.42, 0.42, 0.62};
		const double HitFrom[3] = {0.1, 0.1, 0.16};
		const double HitTo[3] = {0.22, 0.22, 0.3};
		const double ChainFrom[3] = {0.12, 0.12, 0.62};
		const double Damage[3] = {10.0, 12.0, 20.0};
		const double Range[3] = {190.0, 190.0, 230.0};
		const double HalfArc[3] = {1.1, 1.1, 1.4};
		const double Lunge[3] = {250.0, 250.0, 400.0};
		for (int32 Index = 0; Index < Ceniza::ComboStepCount; ++Index)
		{
			Ceniza::FComboStepParams& Step = P.Steps[Index];
			Step.Duration = Duration[Index];
			Step.HitFrom = HitFrom[Index];
			Step.HitTo = HitTo[Index];
			Step.ChainFrom = ChainFrom[Index];
			Step.Damage = Damage[Index];
			Step.Range = Range[Index];
			Step.HalfArc = HalfArc[Index];
			Step.Lunge = Lunge[Index];
		}
		P.InputBuffer = 0.25;
		P.Recovery = 0.15;
		return P;
	}

	inline Ceniza::FPlayerParams PlayerParams()
	{
		Ceniza::FPlayerParams P;
		P.Movement = MovementParams();
		P.Dodge = DodgeParams();
		P.Combo = ComboParams();
		P.AttackMoveFactor = 0.25;
		// No dodge buffer by default: the older motion tests rely on a press being used at once or lost.
		P.DodgeInputBuffer = 0.0;
		return P;
	}

	inline Ceniza::FCameraParams CameraParams()
	{
		Ceniza::FCameraParams P;
		P.Distance = 500.0;
		P.MinDistance = 120.0;
		P.MinPitch = -0.35;
		P.MaxPitch = 1.15;
		P.InitialPitch = 0.28;
		P.CollisionMargin = 30.0;
		P.ZoomOutRate = 4.0;
		P.WallMinDistance = 20.0;
		P.RaiseFullDistance = 40.0;
		P.RaiseHeight = 55.0;
		P.HideRadius = 42.0;
		P.HideTop = 180.0;
		P.HidePointRadius = 46.0;
		P.HideHysteresis = 8.0;
		P.ShowDelay = 0.25;
		P.ShowInterval = 1.05;
		return P;
	}

	/** Fades as in the data. The clip lengths are test data: the swings and the roll last as long as their logic. */
	inline Ceniza::FAnimParams AnimParams()
	{
		Ceniza::FAnimParams P;
		P.BlendLocomotion = 0.15;
		P.BlendAction = 0.08;
		P.WalkSpeed = 240.0;
		P.RunSpeed = 600.0;
		P.AirLoopFrom = 0.2;
		P.AirLoopTo = 0.6;
		P.PulseFadeIn = 0.03;
		P.PulseFadeOut = 0.1;
		const double Lengths[Ceniza::AnimClipCount] = {2.0, 1.0, 0.6, 0.42, 0.42, 0.42, 0.62, 0.4, 0.5, 0.8, 0.4};
		for (int32 Index = 0; Index < Ceniza::AnimClipCount; ++Index)
		{
			P.ClipLength[Index] = Lengths[Index];
		}
		return P;
	}

	inline Ceniza::FFaceParams FaceParams()
	{
		Ceniza::FFaceParams P;
		P.BlinkIntervalMin = 2.5;
		P.BlinkIntervalMax = 6.0;
		P.BlinkDuration = 0.12;
		P.EffortHold = 0.3;
		return P;
	}
} // namespace CenizaTest
