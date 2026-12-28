#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	enum class EScreen : uint8
	{
		/** Content and photosensitivity notice, shown before anything else. */
		Notice,
		/** Start screen: Start, Settings, Quit. */
		Start,
		/** Choice of Alba or Ciro. */
		Select,
		/** In the game (no menu). */
		Playing,
		/** Pause menu over the game. */
		Paused,
		/** The player was defeated: the death screen (retry, or back to the start). */
		Dead,
		/** A panel of the game over the world (dialogue, shop, inventory): the world waits. */
		Panel,
	};

	/**
	 * Which screen is up. Only the order of the screens lives here; the pause itself is FPauseState and what each screen
	 * draws is the game layer's job. Settings is an overlay that can open from the start screen or the pause menu and
	 * closes back to it. Every move returns true if something changed, false if it was not allowed from here.
	 */
	class FScreenFlow
	{
	public:
		/**
		 * Starts at the notice, at the start screen if the notice was already accepted on an earlier start, or straight in the
		 * game (a development shortcut).
		 */
		void Begin(bool bSkipMenus, bool bNoticeSeen = false)
		{
			Screen = bSkipMenus ? EScreen::Playing : (bNoticeSeen ? EScreen::Start : EScreen::Notice);
			bSettings = false;
			bPausedFromPanel = false;
			bPanelFromPause = false;
		}

		/** Starts at the start screen (coming back from the arena: the notice was already read). */
		void BeginAtStart()
		{
			Screen = EScreen::Start;
			bSettings = false;
			bPanelFromPause = false;
		}

		EScreen Get() const { return Screen; }

		bool IsSettingsOpen() const { return bSettings; }

		bool IsPlaying() const { return Screen == EScreen::Playing; }

		/** True while the panel that is up was opened from the pause menu (it closes back to it). */
		bool IsPanelFromPause() const { return Screen == EScreen::Panel && bPanelFromPause; }

		/** True while any menu covers the game. */
		bool IsMenuUp() const { return Screen != EScreen::Playing; }

		/** Forward: Notice to Start, Start to Select, Select to Playing. */
		bool Advance()
		{
			if (bSettings)
			{
				return false;
			}
			switch (Screen)
			{
				case EScreen::Notice:
					Screen = EScreen::Start;
					return true;
				case EScreen::Start:
					Screen = EScreen::Select;
					return true;
				case EScreen::Select:
					Screen = EScreen::Playing;
					return true;
				default:
					return false;
			}
		}

		/** Back: closes Settings; Select to Start; Paused to where it came from; a panel to where it was opened. */
		bool Back()
		{
			if (bSettings)
			{
				bSettings = false;
				return true;
			}
			switch (Screen)
			{
				case EScreen::Select:
					Screen = EScreen::Start;
					return true;
				case EScreen::Paused:
					Screen = bPausedFromPanel ? EScreen::Panel : EScreen::Playing;
					bPausedFromPanel = false;
					return true;
				case EScreen::Panel:
					return ClosePanel();
				default:
					return false;
			}
		}

		bool OpenSettings()
		{
			if (bSettings || (Screen != EScreen::Start && Screen != EScreen::Paused))
			{
				return false;
			}
			bSettings = true;
			return true;
		}

		/** A game panel opens over the world. Only from Playing. */
		bool OpenPanel()
		{
			if (Screen != EScreen::Playing)
			{
				return false;
			}
			Screen = EScreen::Panel;
			bPanelFromPause = false;
			return true;
		}

		/** A panel opens from the pause menu (the inventory): closing it comes back to the pause. */
		bool OpenPanelFromPause()
		{
			if (bSettings || Screen != EScreen::Paused || bPausedFromPanel)
			{
				return false;
			}
			Screen = EScreen::Panel;
			bPanelFromPause = true;
			return true;
		}

		bool ClosePanel()
		{
			if (Screen != EScreen::Panel)
			{
				return false;
			}
			Screen = bPanelFromPause ? EScreen::Paused : EScreen::Playing;
			bPanelFromPause = false;
			return true;
		}

		/** The game pauses (key, or the window lost the focus). From Playing or from a panel, which comes back after. */
		bool Pause()
		{
			// A panel opened from the pause is already part of it: it closes instead.
			if (Screen != EScreen::Playing && (Screen != EScreen::Panel || bPanelFromPause))
			{
				return false;
			}
			bPausedFromPanel = Screen == EScreen::Panel;
			Screen = EScreen::Paused;
			return true;
		}

		/** The player was defeated. Only from Playing. */
		bool Die()
		{
			if (Screen != EScreen::Playing)
			{
				return false;
			}
			Screen = EScreen::Dead;
			return true;
		}

		/** Tries again after a defeat: back to Playing. */
		bool Retry()
		{
			if (Screen != EScreen::Dead)
			{
				return false;
			}
			Screen = EScreen::Playing;
			return true;
		}

		/** Back to the start screen from the pause menu or the death screen (the game is left). */
		bool ToStart()
		{
			if (Screen != EScreen::Paused && Screen != EScreen::Dead)
			{
				return false;
			}
			Screen = EScreen::Start;
			bSettings = false;
			bPausedFromPanel = false;
			bPanelFromPause = false;
			return true;
		}

	private:
		EScreen Screen = EScreen::Notice;
		bool bSettings = false;
		bool bPausedFromPanel = false;
		bool bPanelFromPause = false;
	};
} // namespace Ceniza
