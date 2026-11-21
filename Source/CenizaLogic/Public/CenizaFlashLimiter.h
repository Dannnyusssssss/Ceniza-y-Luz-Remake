#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** Photosensitivity limit: at most this many flashes in any window of FlashWindowSeconds. */
	inline constexpr int32 MaxFlashesPerWindow = 3;
	inline constexpr double FlashWindowSeconds = 1.0;

	/**
	 * Decides whether a flash (hit, ability, boss, lightning, crystal) may be shown. Sliding window over the
	 * last authorized flashes: never more than MaxFlashesPerWindow in any half-open interval of FlashWindowSeconds.
	 * With "Reduce flashing" on, no flash is ever authorized. Time is injected (monotonic seconds) and no memory is allocated.
	 */
	class CENIZALOGIC_API FFlashLimiter
	{
	public:
		/**
		 * Asks for a flash at time NowSeconds. True: show it (it is recorded). False: skip it (it is not recorded,
		 * so refusals never delay later flashes). A time earlier than the last authorized flash counts as that flash's time.
		 */
		bool TryAuthorize(double NowSeconds);

		/** Lowers the limit from the data (Feedback.MaxFlashesPerSecond). Clamped to [0, MaxFlashesPerWindow]: data can never raise it. */
		void SetMaxPerWindow(int32 InMaxPerWindow);

		int32 GetMaxPerWindow() const { return MaxPerWindow; }

		void SetReduceFlashing(bool bInReduceFlashing);
		bool IsReduceFlashing() const { return bReduceFlashing; }

		/** Forgets the recorded flashes (new session, clock restarted). */
		void Reset();

	private:
		/** Times of the last authorized flashes, as a ring. */
		double Times[MaxFlashesPerWindow] = {};
		int32 Count = 0;
		int32 Oldest = 0;
		int32 MaxPerWindow = MaxFlashesPerWindow;
		bool bReduceFlashing = false;
	};
} // namespace Ceniza
