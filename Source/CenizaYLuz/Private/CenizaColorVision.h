#pragma once

#include "CoreMinimal.h"

#include "Rendering/RenderingCommon.h"

#include "CenizaSettings.h"

/**
 * Colour-blind filter: the engine's own corrector (the Slate renderer's colour vision deficiency filter), set to correct the
 * chosen deficiency, never to simulate it. It filters the whole window (the world and the screens).
 */
namespace CenizaColorVision
{
	/**
	 * Strength of the correction, in the renderer's own scale (1 to 10). Not the most: the engine's correction takes the lost
	 * channel out of the picture, so at 10 a saturated green meadow turns almost black (0,120,28 becomes 0,19,0), at 5 it is
	 * 0,49,0 and at 3 it is 0,69,2, still clearly green while red and green stay apart. Chosen by looking at captures of the
	 * window (the result still needs a player with a colour deficiency to judge it).
	 * TODO: move to Data/Balance.csv (Accessibility.ColorBlindSeverity) if the level should be tuned without a build.
	 */
	inline constexpr int32 DefaultSeverity = 3;

	/** The engine's deficiency for our setting (Off is normal vision). */
	EColorVisionDeficiency ToEngineDeficiency(Ceniza::EColorblindMode Mode);

	/** DefaultSeverity; in development builds `-ColorBlindSeverity=<1..10>` replaces it (to compare strengths in captures). */
	int32 ResolveSeverity();

	/**
	 * Sets the filter now. Does nothing in the editor, in commandlets or without a Slate window, so tests and editor sessions
	 * keep their colours. Returns true if it reached the renderer.
	 */
	bool Apply(Ceniza::EColorblindMode Mode);

	/**
	 * Development builds only: `-ColorBlind=<0..3>` on the command line replaces the saved setting at start (the capture
	 * scripts use it). Returns the mode to apply: the override if it is valid, otherwise Saved.
	 */
	Ceniza::EColorblindMode ResolveStartMode(Ceniza::EColorblindMode Saved);
} // namespace CenizaColorVision
