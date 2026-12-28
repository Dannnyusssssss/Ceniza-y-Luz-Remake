#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** Why the game is paused: the menu says it unless the player asked for it. */
	enum class EPauseReason : uint8
	{
		Player,
		FocusLost,
		GamepadLost,
	};

	/**
	 * A gamepad that goes away pauses only the game it was playing: with the keyboard or mouse in hand nothing happens, and
	 * a menu has nothing to pause. On a journey the pause waits for its end.
	 */
	inline bool ShouldPauseForGamepadLoss(bool bGamepadInUse, bool bGameRunning)
	{
		return bGamepadInUse && bGameRunning;
	}

	/**
	 * Pause rules: losing the window focus or the gamepad in use pauses the game, and getting it back does NOT resume it (the
	 * player decides). Only an explicit action of the player (the pause key, a menu button) resumes.
	 */
	class FPauseState
	{
	public:
		/** The window lost the focus: pause. Already paused stays paused, for its first reason. */
		void OnFocusLost() { PauseFor(EPauseReason::FocusLost); }

		/** The gamepad in use was unplugged or ran out: pause. */
		void OnGamepadLost() { PauseFor(EPauseReason::GamepadLost); }

		/** The window got the focus back: nothing changes. */
		void OnFocusRegained() {}

		/** The player pressed the pause key: pause if running, resume if paused. Returns the new state. */
		bool Toggle()
		{
			bPaused = !bPaused;
			Reason = EPauseReason::Player;
			return bPaused;
		}

		/** The player resumed explicitly (menu button). */
		void Resume()
		{
			bPaused = false;
			Reason = EPauseReason::Player;
		}

		bool IsPaused() const { return bPaused; }

		/** Why the current pause started (Player while the game runs). */
		EPauseReason GetReason() const { return Reason; }

		/** True if the current pause was caused by losing the focus. */
		bool WasPausedByFocusLoss() const { return bPaused && Reason == EPauseReason::FocusLost; }

	private:
		void PauseFor(EPauseReason Why)
		{
			if (!bPaused)
			{
				Reason = Why;
			}
			bPaused = true;
		}

		bool bPaused = false;
		EPauseReason Reason = EPauseReason::Player;
	};
} // namespace Ceniza
