#pragma once

#include "CoreMinimal.h"

#include "GenericPlatform/GenericWindow.h"

#include "CenizaSettings.h"

/**
 * Puts the graphics settings of the player into the engine: quality (the engine's scalability level 0 to 3), window mode,
 * resolution, V-Sync and the frame-rate cap. The choice of values is pure (CenizaSettingsChoices.h, CenizaSettings.h); this
 * only talks to the engine. Audio is not applied here: the game has no sound mix yet, so the volumes are saved only.
 */
namespace CenizaDisplay
{
	/**
	 * Applies the graphics settings now (the settings screen's Apply button). Does nothing in the editor, in commandlets or
	 * without a game viewport, so tests and editor sessions keep their own window.
	 */
	CENIZAYLUZ_API void Apply(const Ceniza::FSettings& Settings);

	/**
	 * Applies them when the game starts, once per run. In development builds the command line wins (`-ResX`, `-ResY`, `-ForceRes`,
	 * `-Windowed`, `-Fullscreen`), so the capture scripts and tests keep the window and quality they ask for.
	 * Returns true if it applied them.
	 */
	CENIZAYLUZ_API bool ApplyAtStart(const Ceniza::FSettings& Settings);

	/**
	 * While a menu is up the game is capped at Ceniza::MenuFrameRate (or the player's limit, if lower); in the game the
	 * player's own limit is back. The saved setting never changes.
	 */
	CENIZAYLUZ_API void SetMenuFrameLimit(bool bMenuUp);

	/** Resolutions the screen offers (without repeats). Empty if the engine cannot say. */
	CENIZAYLUZ_API TArray<FIntPoint> GetAvailableResolutions();

	/** The engine's window mode for ours. */
	CENIZAYLUZ_API ::EWindowMode::Type ToEngineWindowMode(Ceniza::EWindowMode Mode);
} // namespace CenizaDisplay
