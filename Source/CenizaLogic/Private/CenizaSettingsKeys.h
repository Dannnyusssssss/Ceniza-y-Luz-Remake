#pragma once

#include "CoreMinimal.h"

#include "CenizaInputBindings.h"

namespace Ceniza::SettingsKeys
{
	// Keys of the settings text. Serialization and parsing both use these names.
	inline constexpr const TCHAR* Version = TEXT("version");
	inline constexpr const TCHAR* Quality = TEXT("quality");
	inline constexpr const TCHAR* ResolutionWidth = TEXT("resolution_width");
	inline constexpr const TCHAR* ResolutionHeight = TEXT("resolution_height");
	inline constexpr const TCHAR* WindowMode = TEXT("window_mode");
	inline constexpr const TCHAR* VSync = TEXT("vsync");
	inline constexpr const TCHAR* FpsLimit = TEXT("fps_limit");
	inline constexpr const TCHAR* Muted = TEXT("muted");
	inline constexpr const TCHAR* MasterVolume = TEXT("volume_master");
	inline constexpr const TCHAR* MusicVolume = TEXT("volume_music");
	inline constexpr const TCHAR* EffectsVolume = TEXT("volume_effects");
	inline constexpr const TCHAR* Sensitivity = TEXT("sensitivity");
	inline constexpr const TCHAR* InvertX = TEXT("invert_x");
	inline constexpr const TCHAR* InvertY = TEXT("invert_y");
	inline constexpr const TCHAR* ReduceFlashing = TEXT("reduce_flashing");
	inline constexpr const TCHAR* ReduceMotion = TEXT("reduce_motion");
	inline constexpr const TCHAR* TextSize = TEXT("text_size");
	inline constexpr const TCHAR* Colorblind = TEXT("colorblind_mode");
	inline constexpr const TCHAR* FieldOfView = TEXT("fov");
	/** Version 3. */
	inline constexpr const TCHAR* DamageTaken = TEXT("damage_taken");
	/** Version 4. */
	inline constexpr const TCHAR* HudAlwaysVisible = TEXT("hud_always_visible");
	inline constexpr const TCHAR* DialogueSpeed = TEXT("dialogue_speed");
	inline constexpr const TCHAR* NoticeSeen = TEXT("notice_seen");

	/** Every single-value key (all versions since 1), to tell known keys from unknown ones. Binding keys are separate. */
	inline constexpr const TCHAR* All[] = {Version, Quality, ResolutionWidth, ResolutionHeight, WindowMode, VSync, FpsLimit, Muted,
		MasterVolume, MusicVolume, EffectsVolume, Sensitivity, InvertX, InvertY, ReduceFlashing, ReduceMotion, TextSize, Colorblind,
		FieldOfView, DamageTaken, HudAlwaysVisible, DialogueSpeed, NoticeSeen};

	/** Version 2: one line per action, `bind_<action id>=slot0;slot1;slot2;slot3`. */
	inline constexpr const TCHAR* BindingPrefix = TEXT("bind_");

	inline FString BindingKey(EGameAction Action)
	{
		return FString(BindingPrefix) + GetActionId(Action);
	}

	/** True if Key is `bind_` plus a known action id. */
	inline bool IsBindingKey(const FString& Key)
	{
		EGameAction Ignored;
		return Key.StartsWith(BindingPrefix, ESearchCase::CaseSensitive) &&
			   TryGetActionFromId(Key.RightChop(FCString::Strlen(BindingPrefix)), Ignored);
	}
} // namespace Ceniza::SettingsKeys

namespace Ceniza::SettingsKeysV0
{
	// Keys that only version 0 used (see MigrateV0ToV1). `quality` kept its name.
	/** Single volume as a whole percent 0-100; became volume_master (0-1). */
	inline constexpr const TCHAR* Volume = TEXT("volume");
	/** 1 fullscreen, 0 windowed; became window_mode. */
	inline constexpr const TCHAR* Fullscreen = TEXT("fullscreen");
	/** Vertical inversion; became invert_y. */
	inline constexpr const TCHAR* Invert = TEXT("invert");
} // namespace Ceniza::SettingsKeysV0
