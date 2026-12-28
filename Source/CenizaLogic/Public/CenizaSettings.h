#pragma once

#include "CoreMinimal.h"

#include "CenizaInputBindings.h"

namespace Ceniza
{
	/**
	 * Current version of the settings format. Changing the format means raising this and adding a migration step.
	 * 2: key and button bindings (one `bind_<action>` line each).
	 * 3: the damage taken setting (`damage_taken`).
	 * 4: interface settings (`hud_always_visible`, `dialogue_speed`, `notice_seen`).
	 */
	inline constexpr int32 SettingsVersion = 4;

	/** Largest settings text accepted, in characters. Anything longer is treated as corrupt. */
	inline constexpr int32 SettingsMaxRawLength = 4096;

	/** Longest key or value accepted in one line (a binding line holds up to four key names). */
	inline constexpr int32 SettingsMaxTokenLength = 160;

	static_assert(BindingSlotCount * MaxKeyNameLength + (BindingSlotCount - 1) <= SettingsMaxTokenLength,
		"A binding line must fit in the token limit.");

	template<typename T>
	struct TSettingRange
	{
		T Min;
		T Max;
		T Default;

		constexpr bool Contains(T Value) const { return Value >= Min && Value <= Max; }

		constexpr T Clamp(T Value) const { return Value < Min ? Min : (Value > Max ? Max : Value); }
	};

	/**
	 * Ranges and defaults of every setting, in one place.
	 * TODO(Hito 1 C): values kept in code for now; move them to Data/ if the data importer ends up covering settings.
	 */
	namespace SettingsLimits
	{
		// Graphics. Quality: 0 Low, 1 Medium, 2 High, 3 Epic.
		inline constexpr TSettingRange<int32> Quality{0, 3, 2};
		inline constexpr TSettingRange<int32> ResolutionWidth{640, 7680, 1920};
		inline constexpr TSettingRange<int32> ResolutionHeight{480, 4320, 1080};
		/** 0 Fullscreen, 1 Borderless window, 2 Windowed. */
		inline constexpr TSettingRange<int32> WindowMode{0, 2, 1};
		/** Frames per second cap; 0 means no cap. A cap, when set, must be at least FpsLimitMinActive. */
		inline constexpr TSettingRange<int32> FpsLimit{0, 360, 60};
		inline constexpr int32 FpsLimitMinActive = 30;

		// Audio. Volumes are linear factors.
		inline constexpr TSettingRange<float> MasterVolume{0.0f, 1.0f, 1.0f};
		inline constexpr TSettingRange<float> MusicVolume{0.0f, 1.0f, 0.7f};
		inline constexpr TSettingRange<float> EffectsVolume{0.0f, 1.0f, 1.0f};

		// Controls. Reference web values for sensitivity.
		inline constexpr TSettingRange<float> Sensitivity{0.2f, 3.0f, 1.0f};

		// Accessibility. Field of view is horizontal, in degrees (the web used 55-100 vertical, default 70).
		inline constexpr TSettingRange<float> FieldOfView{70.0f, 120.0f, 100.0f};
		/** 0 Normal, 1 Large, 2 Extra large. */
		inline constexpr TSettingRange<int32> TextSize{0, 2, 0};
		/** 0 Off, 1 Deuteranopia, 2 Protanopia, 3 Tritanopia. */
		inline constexpr TSettingRange<int32> Colorblind{0, 3, 0};
		/** 0 Normal, 1 Reduced (a blow does Health.ReducedDamageFactor of its damage). */
		inline constexpr TSettingRange<int32> DamageTaken{0, 1, 0};

		// Interface.
		/** 0 Slow, 1 Normal, 2 Instant. */
		inline constexpr TSettingRange<int32> DialogueSpeed{0, 2, 1};
	} // namespace SettingsLimits

	enum class EWindowMode : uint8
	{
		Fullscreen = 0,
		Borderless = 1,
		Windowed = 2,
	};

	enum class ETextSize : uint8
	{
		Normal = 0,
		Large = 1,
		ExtraLarge = 2,
	};

	enum class EColorblindMode : uint8
	{
		Off = 0,
		Deuteranopia = 1,
		Protanopia = 2,
		Tritanopia = 3,
	};

	enum class EDamageTaken : uint8
	{
		Normal = 0,
		Reduced = 1,
	};

	enum class EDialogueSpeed : uint8
	{
		Slow = 0,
		Normal = 1,
		Instant = 2,
	};

	/** All player settings. A default-constructed value holds the defaults. */
	struct FSettings
	{
		int32 Version = SettingsVersion;

		// Graphics
		int32 Quality = SettingsLimits::Quality.Default;
		int32 ResolutionWidth = SettingsLimits::ResolutionWidth.Default;
		int32 ResolutionHeight = SettingsLimits::ResolutionHeight.Default;
		EWindowMode WindowMode = static_cast<EWindowMode>(SettingsLimits::WindowMode.Default);
		bool bVSync = true;
		int32 FpsLimit = SettingsLimits::FpsLimit.Default;

		// Audio
		bool bMuted = false;
		float MasterVolume = SettingsLimits::MasterVolume.Default;
		float MusicVolume = SettingsLimits::MusicVolume.Default;
		float EffectsVolume = SettingsLimits::EffectsVolume.Default;

		// Controls
		float Sensitivity = SettingsLimits::Sensitivity.Default;
		bool bInvertX = false;
		bool bInvertY = false;
		/** Key and gamepad bindings (version 2). */
		FInputBindings Bindings = MakeDefaultBindings();

		// Accessibility
		bool bReduceFlashing = false;
		bool bReduceMotion = false;
		ETextSize TextSize = static_cast<ETextSize>(SettingsLimits::TextSize.Default);
		EColorblindMode Colorblind = static_cast<EColorblindMode>(SettingsLimits::Colorblind.Default);
		float FieldOfView = SettingsLimits::FieldOfView.Default;
		/** Damage received from enemies: normal or reduced (Health.ReducedDamageFactor). */
		EDamageTaken DamageTaken = static_cast<EDamageTaken>(SettingsLimits::DamageTaken.Default);

		// Interface (version 4)
		/** The whole HUD stays on screen instead of hiding when it has nothing to say. */
		bool bHudAlwaysVisible = false;
		EDialogueSpeed DialogueSpeed = static_cast<EDialogueSpeed>(SettingsLimits::DialogueSpeed.Default);
		/** The content notice of the first start was already shown. Not a preference: see MakeRestoredSettings. */
		bool bNoticeSeen = false;

		bool operator==(const FSettings& Other) const = default;
	};

	/** What came out of reading a settings text. */
	struct FSettingsParseResult
	{
		/** Always valid: defaults wherever the text had nothing usable. */
		FSettings Settings;
		/** The text was empty, too long, binary, without a valid version or from a newer game: all defaults were used. */
		bool bWasCorrupt = false;
		/** The text came from an older version and was upgraded. */
		bool bMigrated = false;
		/** Version found in the text (-1 if corrupt). */
		int32 SourceVersion = -1;
		/** Entries with a bad format, a wrong type, a value out of range or repeated: their default was used. */
		int32 InvalidEntryCount = 0;
		/** Known settings the text did not have: their default was used. */
		int32 MissingEntryCount = 0;
		/** Keys that are not settings of this version: ignored. */
		int32 UnknownEntryCount = 0;
	};

	/** Forces every field into its allowed range (an invalid frame-rate cap becomes the minimum cap). */
	CENIZALOGIC_API FSettings SanitizeSettings(const FSettings& Settings);

	/**
	 * The settings after "Restore defaults": every preference back to its default, keeping what only records that something
	 * happened (the notice was seen). Deleting the game data does not go through here: it starts from nothing.
	 */
	CENIZALOGIC_API FSettings MakeRestoredSettings(const FSettings& Current);

	/** Writes the settings as text, one `key=value` per line, with the current version first. Sanitizes first. */
	CENIZALOGIC_API FString SerializeSettings(const FSettings& Settings);

	/**
	 * Reads settings text. Validates length, type and range of every value; ignores unknown keys; fills missing
	 * or invalid ones with their default; upgrades old versions. Never fails: bad input gives defaults and flags.
	 */
	CENIZALOGIC_API FSettingsParseResult ParseSettings(const FString& Text);

	/**
	 * True only for a whole, untouched settings text of the current version: exactly what SerializeSettings writes for
	 * what it says. ParseSettings fills what is missing with defaults, so it cannot tell a file cut in half; this can,
	 * even when the cut is inside the last value (every line, the last one too, ends in a line break).
	 */
	CENIZALOGIC_API bool IsCompleteSettingsText(const FString& Text);
} // namespace Ceniza
