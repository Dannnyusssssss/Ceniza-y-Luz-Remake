#include "CenizaFlashLimiter.h"

namespace Ceniza
{
	bool FFlashLimiter::TryAuthorize(double NowSeconds)
	{
		if (bReduceFlashing || !FMath::IsFinite(NowSeconds))
		{
			return false;
		}

		// Newest recorded time: never let a clock that goes backwards open extra room.
		if (Count > 0)
		{
			const double Newest = Times[(Oldest + Count - 1) % MaxFlashesPerWindow];
			NowSeconds = FMath::Max(NowSeconds, Newest);
		}

		// Forget the flashes that have left the window.
		while (Count > 0 && NowSeconds - Times[Oldest] >= FlashWindowSeconds)
		{
			Oldest = (Oldest + 1) % MaxFlashesPerWindow;
			--Count;
		}

		if (Count >= MaxPerWindow)
		{
			return false;
		}

		Times[(Oldest + Count) % MaxFlashesPerWindow] = NowSeconds;
		++Count;
		return true;
	}

	void FFlashLimiter::SetMaxPerWindow(int32 InMaxPerWindow)
	{
		MaxPerWindow = FMath::Clamp(InMaxPerWindow, 0, MaxFlashesPerWindow);
	}

	void FFlashLimiter::SetReduceFlashing(bool bInReduceFlashing)
	{
		bReduceFlashing = bInReduceFlashing;
	}

	void FFlashLimiter::Reset()
	{
		Count = 0;
		Oldest = 0;
	}
} // namespace Ceniza
