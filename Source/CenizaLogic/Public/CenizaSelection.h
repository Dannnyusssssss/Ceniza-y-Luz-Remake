#pragma once

#include "CoreMinimal.h"

/*
 * The rules of the choice between the twins: which one has the focus and how each one is posed and lit at any moment. There
 * is only a target (the focus) and values that move towards it, so the choice can change at any time without a jump. The
 * game layer draws what this says; it keeps no state of its own about the scene.
 */
namespace Ceniza
{
	/** 0 is Alba (on the left), 1 is Ciro. */
	inline constexpr int32 SelectTwinCount = 2;

	/** Seconds from one focus to the other, and with "Reduce motion" (a plain fade of pose and light). */
	inline constexpr double SelectSwitchSeconds = 0.45;
	inline constexpr double SelectCalmSwitchSeconds = 0.20;

	/** The focused twin walks this far towards the camera, and the camera leans this far to its side. */
	inline constexpr double SelectStepCm = 60.0;
	inline constexpr double SelectCameraShiftCm = 15.0;

	/** Share of its light a twin keeps without the focus. */
	inline constexpr double SelectUnfocusedLight = 0.45;

	/** The Blade lights up or goes out in this long, and goes out in this long once the choice is made. */
	inline constexpr double SelectBladeSeconds = 0.3;
	inline constexpr double SelectPutOutSeconds = 0.8;

	/** With "Reduce flashing" both Blades hold this brightness, whoever has the focus. */
	inline constexpr double SelectSteadyBlade = 0.5;

	/** The walk blends fully in, and out, within this share of the way. */
	inline constexpr double SelectGaitBlendShare = 0.2;

	/** Degrees per second the player turns the focused twin with keys or a stick pushed all the way. */
	inline constexpr double SelectTurnSpeed = 150.0;
	/** Degrees per design pixel of a drag, and per click on the hint. */
	inline constexpr double SelectDragDegrees = 0.4;
	inline constexpr double SelectClickTurnDegrees = 45.0;

	struct FSelectOptions
	{
		bool bReduceMotion = false;
		bool bReduceFlashing = false;
		/** Ground speed of the walk clip in cm/s (Player.WalkSpeed): the clip advances with the distance, so no foot slides. */
		double WalkSpeed = 0.0;
	};

	/** What one twin looks like now. */
	struct FSelectTwinView
	{
		/** Distance walked from its mark towards the camera, in cm. */
		double StepCm = 0.0;
		/** 0: looks towards its twin. 1: looks at the camera. */
		double Facing = 0.0;
		/** The player's own turn on top of that, in degrees (-180 to 180). */
		double TurnDegrees = 0.0;
		/** Share of the full light, SelectUnfocusedLight to 1. */
		double Light = SelectUnfocusedLight;
		/** Brightness of the Blade, 0 (out) to 1. */
		double Blade = 0.0;
		/** Weight of the walk clip over the idle one, 0 to 1, and the time in it. */
		double WalkWeight = 0.0;
		double WalkSeconds = 0.0;
	};

	class CENIZALOGIC_API FSelectScene
	{
	public:
		/** Both twins on their marks, unlit; InitialTwin has the focus and comes forward from there. */
		void Start(const FSelectOptions& InOptions, int32 InitialTwin = 0);

		/** The focus moves to a twin. False if nothing changed (same one, no such one, or the choice is made). */
		bool Focus(int32 Twin);

		/** The player turns the focused twin. It faces front again when the focus changes. */
		void Turn(double Degrees);

		/** The choice is made: the chosen twin's Blade goes out. Nothing else can be chosen after. */
		void Confirm();

		/** The player does not wait for the Blade. */
		void Skip();

		void Advance(double Dt);

		int32 GetFocus() const { return Focused; }
		bool IsConfirmed() const { return bConfirmed; }

		/** The choice is made and the Blade is out: the game can start. */
		bool IsDone() const { return bConfirmed && PutOut >= SelectPutOutSeconds; }

		FSelectTwinView GetTwin(int32 Twin) const;

		/** Sideways lean of the camera in cm: negative towards Alba, positive towards Ciro. */
		double GetCameraShift() const;

	private:
		struct FTwin
		{
			/** Linear share of the way from the mark (0) to the focus (1). */
			double Progress = 0.0;
			double Blade = 0.0;
			double Turn = 0.0;
			bool bReturning = false;
		};

		double GetSwitchSeconds() const { return Options.bReduceMotion ? SelectCalmSwitchSeconds : SelectSwitchSeconds; }

		FSelectOptions Options;
		FTwin Twins[SelectTwinCount];
		int32 Focused = 0;
		bool bConfirmed = false;
		double PutOut = 0.0;
		/** The chosen Blade's brightness when the choice was made. */
		double BladeAtConfirm = 0.0;
	};
} // namespace Ceniza
