#include "CenizaSettings.h"

#include "CenizaSettingsKeys.h"

namespace Ceniza
{
	namespace
	{
		/** Decimal places written for floats: enough for every step the UI offers. */
		constexpr int32 FloatDecimals = 3;
	} // namespace

	FSettings SanitizeSettings(const FSettings& Settings)
	{
		namespace L = SettingsLimits;
		FSettings Out = Settings;
		Out.Version = SettingsVersion;
		Out.Quality = L::Quality.Clamp(Out.Quality);
		Out.ResolutionWidth = L::ResolutionWidth.Clamp(Out.ResolutionWidth);
		Out.ResolutionHeight = L::ResolutionHeight.Clamp(Out.ResolutionHeight);
		Out.WindowMode = static_cast<EWindowMode>(L::WindowMode.Clamp(static_cast<int32>(Out.WindowMode)));
		Out.FpsLimit = L::FpsLimit.Clamp(Out.FpsLimit);
		if (Out.FpsLimit != 0 && Out.FpsLimit < L::FpsLimitMinActive)
		{
			Out.FpsLimit = L::FpsLimitMinActive;
		}
		Out.MasterVolume = L::MasterVolume.Clamp(Out.MasterVolume);
		Out.MusicVolume = L::MusicVolume.Clamp(Out.MusicVolume);
		Out.EffectsVolume = L::EffectsVolume.Clamp(Out.EffectsVolume);
		Out.Sensitivity = L::Sensitivity.Clamp(Out.Sensitivity);
		Out.TextSize = static_cast<ETextSize>(L::TextSize.Clamp(static_cast<int32>(Out.TextSize)));
		Out.Colorblind = static_cast<EColorblindMode>(L::Colorblind.Clamp(static_cast<int32>(Out.Colorblind)));
		Out.FieldOfView = L::FieldOfView.Clamp(Out.FieldOfView);
		Out.DamageTaken = static_cast<EDamageTaken>(L::DamageTaken.Clamp(static_cast<int32>(Out.DamageTaken)));
		Out.DialogueSpeed = static_cast<EDialogueSpeed>(L::DialogueSpeed.Clamp(static_cast<int32>(Out.DialogueSpeed)));
		Out.Bindings = SanitizeBindings(Out.Bindings);
		return Out;
	}

	FSettings MakeRestoredSettings(const FSettings& Current)
	{
		FSettings Restored;
		Restored.bNoticeSeen = Current.bNoticeSeen;
		return Restored;
	}

	bool IsCompleteSettingsText(const FString& Text)
	{
		const FSettingsParseResult Parse = ParseSettings(Text);
		return !Parse.bWasCorrupt && SerializeSettings(Parse.Settings).Equals(Text, ESearchCase::CaseSensitive);
	}

	FString SerializeSettings(const FSettings& Input)
	{
		const FSettings S = SanitizeSettings(Input);
		FString Out;
		Out.Reserve(SettingsMaxRawLength / 8);

		const auto AddInt = [&Out](const TCHAR* Key, int32 Value) { Out += FString::Printf(TEXT("%s=%d\n"), Key, Value); };
		const auto AddBool = [&AddInt](const TCHAR* Key, bool bValue) { AddInt(Key, bValue ? 1 : 0); };
		const auto AddFloat = [&Out](const TCHAR* Key, float Value)
		{ Out += FString::Printf(TEXT("%s=%.*f\n"), Key, FloatDecimals, Value); };

		AddInt(SettingsKeys::Version, S.Version);
		AddInt(SettingsKeys::Quality, S.Quality);
		AddInt(SettingsKeys::ResolutionWidth, S.ResolutionWidth);
		AddInt(SettingsKeys::ResolutionHeight, S.ResolutionHeight);
		AddInt(SettingsKeys::WindowMode, static_cast<int32>(S.WindowMode));
		AddBool(SettingsKeys::VSync, S.bVSync);
		AddInt(SettingsKeys::FpsLimit, S.FpsLimit);
		AddBool(SettingsKeys::Muted, S.bMuted);
		AddFloat(SettingsKeys::MasterVolume, S.MasterVolume);
		AddFloat(SettingsKeys::MusicVolume, S.MusicVolume);
		AddFloat(SettingsKeys::EffectsVolume, S.EffectsVolume);
		AddFloat(SettingsKeys::Sensitivity, S.Sensitivity);
		AddBool(SettingsKeys::InvertX, S.bInvertX);
		AddBool(SettingsKeys::InvertY, S.bInvertY);
		AddBool(SettingsKeys::ReduceFlashing, S.bReduceFlashing);
		AddBool(SettingsKeys::ReduceMotion, S.bReduceMotion);
		AddInt(SettingsKeys::TextSize, static_cast<int32>(S.TextSize));
		AddInt(SettingsKeys::Colorblind, static_cast<int32>(S.Colorblind));
		AddFloat(SettingsKeys::FieldOfView, S.FieldOfView);
		AddInt(SettingsKeys::DamageTaken, static_cast<int32>(S.DamageTaken));
		AddBool(SettingsKeys::HudAlwaysVisible, S.bHudAlwaysVisible);
		AddInt(SettingsKeys::DialogueSpeed, static_cast<int32>(S.DialogueSpeed));
		AddBool(SettingsKeys::NoticeSeen, S.bNoticeSeen);
		for (int32 Index = 0; Index < GameActionCount; ++Index)
		{
			const EGameAction Action = static_cast<EGameAction>(Index);
			Out += FString::Printf(TEXT("%s=%s\n"), *SettingsKeys::BindingKey(Action), *SerializeActionBinding(S.Bindings.Get(Action)));
		}
		return Out;
	}
} // namespace Ceniza
