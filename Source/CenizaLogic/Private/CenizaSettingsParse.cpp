#include "CenizaSettings.h"

#include "CenizaSettingsKeys.h"
#include "CenizaSettingsMigrate.h"
#include "CenizaSettingsText.h"

namespace Ceniza
{
	namespace
	{
		using namespace SettingsText;

		constexpr TCHAR CommentChar = TEXT('#');

		/** Reads typed, range-checked values from the key map. A missing or bad one leaves the output untouched (its default). */
		class FReader
		{
		public:
			explicit FReader(const FValueMap& InValues) : Values(InValues) {}

			int32 Missing = 0;
			int32 Invalid = 0;

			void ReadInt(const TCHAR* Key, const TSettingRange<int32>& Range, int32& Out)
			{
				int32 Parsed = 0;
				if (const FString* Raw = Find(Key))
				{
					if (TryParseInt(*Raw, Parsed) && Range.Contains(Parsed))
					{
						Out = Parsed;
					}
					else
					{
						++Invalid;
					}
				}
			}

			template<typename TEnum>
			void ReadEnum(const TCHAR* Key, const TSettingRange<int32>& Range, TEnum& Out)
			{
				int32 Value = static_cast<int32>(Out);
				ReadInt(Key, Range, Value);
				Out = static_cast<TEnum>(Value);
			}

			void ReadFloat(const TCHAR* Key, const TSettingRange<float>& Range, float& Out)
			{
				float Parsed = 0.0f;
				if (const FString* Raw = Find(Key))
				{
					if (TryParseFloat(*Raw, Parsed) && Range.Contains(Parsed))
					{
						Out = Parsed;
					}
					else
					{
						++Invalid;
					}
				}
			}

			void ReadBool(const TCHAR* Key, bool& Out)
			{
				bool Parsed = false;
				if (const FString* Raw = Find(Key))
				{
					if (TryParseBool(*Raw, Parsed))
					{
						Out = Parsed;
					}
					else
					{
						++Invalid;
					}
				}
			}

			/** One action's keys. A bad line leaves that action with its standard keys. */
			void ReadBinding(EGameAction Action, FActionBinding& Out)
			{
				const FString Key = SettingsKeys::BindingKey(Action);
				if (const FString* Raw = Find(*Key))
				{
					if (!TryParseActionBinding(Action, *Raw, Out))
					{
						++Invalid;
					}
				}
			}

		private:
			const FString* Find(const TCHAR* Key)
			{
				const FString* Found = Values.Find(Key);
				if (!Found)
				{
					++Missing;
				}
				return Found;
			}

			const FValueMap& Values;
		};

		/** Splits `key=value` lines into a map. Bad, over-long and repeated lines are counted and skipped (the first repeat wins). */
		FValueMap SplitEntries(const FString& Text, int32& Invalid)
		{
			FValueMap Values;
			TArray<FString> Lines;
			Text.ParseIntoArrayLines(Lines, false);
			for (const FString& Line : Lines)
			{
				const FString Trimmed = Line.TrimStartAndEnd();
				if (Trimmed.IsEmpty() || Trimmed[0] == CommentChar)
				{
					continue;
				}
				FString Key;
				FString Value;
				if (!Trimmed.Split(TEXT("="), &Key, &Value))
				{
					++Invalid;
					continue;
				}
				Key.TrimStartAndEndInline();
				Value.TrimStartAndEndInline();
				const bool bBadSize = Key.IsEmpty() || Key.Len() > SettingsMaxTokenLength || Value.Len() > SettingsMaxTokenLength;
				if (bBadSize || Values.Contains(Key))
				{
					++Invalid;
					continue;
				}
				Values.Add(MoveTemp(Key), MoveTemp(Value));
			}
			return Values;
		}

		int32 CountUnknownKeys(const FValueMap& Values)
		{
			int32 Unknown = 0;
			for (const TPair<FString, FString>& Entry : Values)
			{
				bool bKnown = SettingsKeys::IsBindingKey(Entry.Key);
				for (const TCHAR* Known : SettingsKeys::All)
				{
					bKnown = bKnown || Entry.Key == Known;
				}
				Unknown += bKnown ? 0 : 1;
			}
			return Unknown;
		}

		/** Reads the entries of the current version (older ones were upgraded to this form before). */
		void ReadCurrent(const FValueMap& Values, FSettingsParseResult& Result)
		{
			namespace L = SettingsLimits;
			FSettings& S = Result.Settings;
			FReader Reader(Values);

			Reader.ReadInt(SettingsKeys::Quality, L::Quality, S.Quality);
			Reader.ReadInt(SettingsKeys::ResolutionWidth, L::ResolutionWidth, S.ResolutionWidth);
			Reader.ReadInt(SettingsKeys::ResolutionHeight, L::ResolutionHeight, S.ResolutionHeight);
			Reader.ReadEnum(SettingsKeys::WindowMode, L::WindowMode, S.WindowMode);
			Reader.ReadBool(SettingsKeys::VSync, S.bVSync);

			const int32 InvalidBeforeFps = Reader.Invalid;
			Reader.ReadInt(SettingsKeys::FpsLimit, L::FpsLimit, S.FpsLimit);
			if (Reader.Invalid == InvalidBeforeFps && S.FpsLimit != 0 && S.FpsLimit < L::FpsLimitMinActive)
			{
				// In range but not a usable cap (1-29): treated as invalid.
				S.FpsLimit = L::FpsLimit.Default;
				++Reader.Invalid;
			}

			Reader.ReadBool(SettingsKeys::Muted, S.bMuted);
			Reader.ReadFloat(SettingsKeys::MasterVolume, L::MasterVolume, S.MasterVolume);
			Reader.ReadFloat(SettingsKeys::MusicVolume, L::MusicVolume, S.MusicVolume);
			Reader.ReadFloat(SettingsKeys::EffectsVolume, L::EffectsVolume, S.EffectsVolume);
			Reader.ReadFloat(SettingsKeys::Sensitivity, L::Sensitivity, S.Sensitivity);
			Reader.ReadBool(SettingsKeys::InvertX, S.bInvertX);
			Reader.ReadBool(SettingsKeys::InvertY, S.bInvertY);
			Reader.ReadBool(SettingsKeys::ReduceFlashing, S.bReduceFlashing);
			Reader.ReadBool(SettingsKeys::ReduceMotion, S.bReduceMotion);
			Reader.ReadEnum(SettingsKeys::TextSize, L::TextSize, S.TextSize);
			Reader.ReadEnum(SettingsKeys::Colorblind, L::Colorblind, S.Colorblind);
			Reader.ReadFloat(SettingsKeys::FieldOfView, L::FieldOfView, S.FieldOfView);
			Reader.ReadEnum(SettingsKeys::DamageTaken, L::DamageTaken, S.DamageTaken);
			Reader.ReadBool(SettingsKeys::HudAlwaysVisible, S.bHudAlwaysVisible);
			Reader.ReadEnum(SettingsKeys::DialogueSpeed, L::DialogueSpeed, S.DialogueSpeed);
			Reader.ReadBool(SettingsKeys::NoticeSeen, S.bNoticeSeen);

			for (int32 Index = 0; Index < GameActionCount; ++Index)
			{
				const EGameAction Action = static_cast<EGameAction>(Index);
				Reader.ReadBinding(Action, S.Bindings.GetMutable(Action));
			}
			if (!AreBindingsValid(S.Bindings))
			{
				// Each line was fine alone but together they share a key: nothing can be trusted, back to the standard ones.
				RestoreDefaults(S.Bindings);
				++Reader.Invalid;
			}

			Result.InvalidEntryCount += Reader.Invalid;
			Result.MissingEntryCount += Reader.Missing;
		}

		FSettingsParseResult MakeCorruptResult()
		{
			FSettingsParseResult Result;
			Result.bWasCorrupt = true;
			return Result;
		}
	} // namespace

	FSettingsParseResult ParseSettings(const FString& Text)
	{
		if (Text.Len() > SettingsMaxRawLength || Text.TrimStartAndEnd().IsEmpty() || !IsPlainText(Text))
		{
			return MakeCorruptResult();
		}

		FSettingsParseResult Result;
		FValueMap Values = SplitEntries(Text, Result.InvalidEntryCount);

		// The version decides how to read everything else: without a valid one the text cannot be trusted.
		int32 Version = 0;
		const FString* RawVersion = Values.Find(SettingsKeys::Version);
		if (!RawVersion || !TryParseInt(*RawVersion, Version) || Version < 0 || Version > SettingsVersion)
		{
			return MakeCorruptResult();
		}
		Result.SourceVersion = Version;

		for (int32 From = Version; From < SettingsVersion; ++From)
		{
			Result.bMigrated = true;
			MigrateSettingsValues(From, Values, Result.InvalidEntryCount);
		}

		Result.UnknownEntryCount = CountUnknownKeys(Values);
		ReadCurrent(Values, Result);
		Result.Settings.Version = SettingsVersion;
		return Result;
	}
} // namespace Ceniza
