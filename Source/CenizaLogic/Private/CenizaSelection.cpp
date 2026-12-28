#include "CenizaSelection.h"

namespace Ceniza
{
	namespace
	{
		/** Longest step taken at once: a stalled frame never needs more than this to settle. */
		constexpr double LongestStep = 2.0;

		/** Value moved towards Target by at most Delta. */
		double Towards(double Value, double Target, double Delta)
		{
			return Value < Target ? FMath::Min(Value + Delta, Target) : FMath::Max(Value - Delta, Target);
		}

		/** Slow at both ends. */
		double Ease(double Share)
		{
			return Share * Share * (3.0 - 2.0 * Share);
		}
	} // namespace

	void FSelectScene::Start(const FSelectOptions& InOptions, int32 InitialTwin)
	{
		Options = InOptions;
		Focused = FMath::Clamp(InitialTwin, 0, SelectTwinCount - 1);
		bConfirmed = false;
		PutOut = 0.0;
		BladeAtConfirm = 0.0;
		for (FTwin& Twin : Twins)
		{
			Twin = FTwin();
			Twin.Blade = Options.bReduceFlashing ? SelectSteadyBlade : 0.0;
		}
	}

	bool FSelectScene::Focus(int32 Twin)
	{
		if (bConfirmed || Twin == Focused || Twin < 0 || Twin >= SelectTwinCount)
		{
			return false;
		}
		Focused = Twin;
		for (FTwin& Each : Twins)
		{
			Each.bReturning = true;
		}
		return true;
	}

	void FSelectScene::Turn(double Degrees)
	{
		if (bConfirmed || !FMath::IsFinite(Degrees))
		{
			return;
		}
		FTwin& Twin = Twins[Focused];
		Twin.Turn = FMath::UnwindDegrees(Twin.Turn + FMath::Fmod(Degrees, 360.0));
		Twin.bReturning = false;
	}

	void FSelectScene::Confirm()
	{
		if (!bConfirmed)
		{
			bConfirmed = true;
			BladeAtConfirm = Twins[Focused].Blade;
		}
	}

	void FSelectScene::Skip()
	{
		if (bConfirmed)
		{
			PutOut = SelectPutOutSeconds;
		}
	}

	void FSelectScene::Advance(double Dt)
	{
		if (!(Dt > 0.0))
		{
			return;
		}
		Dt = FMath::Min(Dt, LongestStep);
		const double Switch = GetSwitchSeconds();
		for (int32 Index = 0; Index < SelectTwinCount; ++Index)
		{
			FTwin& Twin = Twins[Index];
			const double Target = Index == Focused ? 1.0 : 0.0;
			Twin.Progress = Towards(Twin.Progress, Target, Dt / Switch);
			if (!Options.bReduceFlashing)
			{
				Twin.Blade = Towards(Twin.Blade, Target, Dt / SelectBladeSeconds);
			}
			if (Twin.bReturning)
			{
				// The longest way back to the front takes as long as a change of focus.
				Twin.Turn = Towards(Twin.Turn, 0.0, Dt * 180.0 / Switch);
				Twin.bReturning = Twin.Turn != 0.0;
			}
		}
		if (bConfirmed)
		{
			PutOut = FMath::Min(PutOut + Dt, SelectPutOutSeconds);
		}
	}

	FSelectTwinView FSelectScene::GetTwin(int32 Twin) const
	{
		FSelectTwinView View;
		if (Twin < 0 || Twin >= SelectTwinCount)
		{
			return View;
		}
		const FTwin& State = Twins[Twin];
		const double Eased = Ease(State.Progress);
		View.Facing = Eased;
		View.TurnDegrees = State.Turn;
		View.Light = FMath::Lerp(SelectUnfocusedLight, 1.0, Eased);
		View.Blade = State.Blade;
		if (bConfirmed && Twin == Focused)
		{
			View.Blade = BladeAtConfirm * (1.0 - PutOut / SelectPutOutSeconds);
		}
		if (!Options.bReduceMotion)
		{
			View.StepCm = SelectStepCm * Eased;
			const double FromAnEnd = FMath::Min(State.Progress, 1.0 - State.Progress);
			View.WalkWeight = FMath::Clamp(FromAnEnd / SelectGaitBlendShare, 0.0, 1.0);
			// The time follows the distance: walking back plays the same frames in reverse.
			View.WalkSeconds = Options.WalkSpeed > 0.0 ? View.StepCm / Options.WalkSpeed : 0.0;
		}
		return View;
	}

	double FSelectScene::GetCameraShift() const
	{
		return Options.bReduceMotion ? 0.0 : SelectCameraShiftCm * (Ease(Twins[1].Progress) - Ease(Twins[0].Progress));
	}
} // namespace Ceniza
