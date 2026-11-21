#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/**
	 * Pause rules: losing the window focus pauses the game, and getting the focus back does NOT resume it (the
	 * player decides). Only an explicit action of the player (the pause key, a menu button) resumes.
	 */
	class FPauseState
	{
	public:
		/** The window lost the focus: pause. Already paused stays paused. */
		void OnFocusLost()
		{
			if (!bPaused)
			{
				bPausedByFocusLoss = true;
			}
			bPaused = true;
		}

		/** The window got the focus back: nothing changes. */
		void OnFocusRegained() {}

		/** The player pressed the pause key: pause if running, resume if paused. Returns the new state. */
		bool Toggle()
		{
			bPaused = !bPaused;
			bPausedByFocusLoss = false;
			return bPaused;
		}

		/** The player resumed explicitly (menu button). */
		void Resume()
		{
			bPaused = false;
			bPausedByFocusLoss = false;
		}

		bool IsPaused() const { return bPaused; }

		/** True if the current pause was caused by losing the focus (the menu can say so). */
		bool WasPausedByFocusLoss() const { return bPaused && bPausedByFocusLoss; }

	private:
		bool bPaused = false;
		bool bPausedByFocusLoss = false;
	};
} // namespace Ceniza
