#include "CenizaSettingsMigrate.h"

#include "CenizaSettings.h"
#include "CenizaSettingsKeys.h"

namespace Ceniza
{
	namespace
	{
		using namespace SettingsText;

		/**
		 * Version 0 -> 1. Version 0 kept a single volume in percent, a fullscreen flag, a `quality` of 0-2 and `invert`.
		 * Keys already present in v1 form win over the old ones. Old values that do not parse are dropped (count as invalid).
		 */
		void MigrateV0ToV1(FValueMap& Values, int32& Invalid)
		{
			const auto Take = [&Values](const TCHAR* Key, FString& Out)
			{
				FString Removed;
				if (Values.RemoveAndCopyValue(Key, Removed))
				{
					Out = MoveTemp(Removed);
					return true;
				}
				return false;
			};

			FString Raw;
			if (Take(SettingsKeysV0::Volume, Raw))
			{
				int32 Percent = 0;
				if (TryParseInt(Raw, Percent) && Percent >= 0 && Percent <= 100)
				{
					if (!Values.Contains(SettingsKeys::MasterVolume))
					{
						Values.Add(SettingsKeys::MasterVolume, FString::Printf(TEXT("%.3f"), Percent / 100.0));
					}
				}
				else
				{
					++Invalid;
				}
			}
			if (Take(SettingsKeysV0::Fullscreen, Raw))
			{
				bool bFullscreen = false;
				if (TryParseBool(Raw, bFullscreen))
				{
					if (!Values.Contains(SettingsKeys::WindowMode))
					{
						const EWindowMode Mode = bFullscreen ? EWindowMode::Fullscreen : EWindowMode::Windowed;
						Values.Add(SettingsKeys::WindowMode, FString::FromInt(static_cast<int32>(Mode)));
					}
				}
				else
				{
					++Invalid;
				}
			}
			if (Take(SettingsKeysV0::Invert, Raw))
			{
				bool bInvert = false;
				if (TryParseBool(Raw, bInvert))
				{
					if (!Values.Contains(SettingsKeys::InvertY))
					{
						Values.Add(SettingsKeys::InvertY, bInvert ? TEXT("1") : TEXT("0"));
					}
				}
				else
				{
					++Invalid;
				}
			}
		}

		/**
		 * Version 1 -> 2. Version 1 had no key bindings: the player had the standard ones. The step writes the standard
		 * bindings as entries (unless the text already has them) so that the current reader finds a complete set.
		 */
		void MigrateV1ToV2(FValueMap& Values)
		{
			const FInputBindings Defaults = MakeDefaultBindings();
			for (int32 Index = 0; Index < GameActionCount; ++Index)
			{
				const EGameAction Action = static_cast<EGameAction>(Index);
				const FString Key = SettingsKeys::BindingKey(Action);
				if (!Values.Contains(Key))
				{
					Values.Add(Key, SerializeActionBinding(Defaults.Get(Action)));
				}
			}
		}

		/** Version 2 -> 3. Version 2 had no damage setting: the player took normal damage. */
		void MigrateV2ToV3(FValueMap& Values)
		{
			if (!Values.Contains(SettingsKeys::DamageTaken))
			{
				Values.Add(SettingsKeys::DamageTaken, FString::FromInt(static_cast<int32>(EDamageTaken::Normal)));
			}
		}

		/** Version 3 -> 4. Version 3 had no interface settings, and the player had not been shown the current notice. */
		void MigrateV3ToV4(FValueMap& Values)
		{
			const auto AddIfMissing = [&Values](const TCHAR* Key, int32 Value)
			{
				if (!Values.Contains(Key))
				{
					Values.Add(Key, FString::FromInt(Value));
				}
			};
			AddIfMissing(SettingsKeys::HudAlwaysVisible, 0);
			AddIfMissing(SettingsKeys::DialogueSpeed, static_cast<int32>(EDialogueSpeed::Normal));
			AddIfMissing(SettingsKeys::NoticeSeen, 0);
		}
	} // namespace

	void MigrateSettingsValues(int32 FromVersion, FValueMap& Values, int32& Invalid)
	{
		switch (FromVersion)
		{
			case 0:
				MigrateV0ToV1(Values, Invalid);
				break;
			case 1:
				MigrateV1ToV2(Values);
				break;
			case 2:
				MigrateV2ToV3(Values);
				break;
			case 3:
				MigrateV3ToV4(Values);
				break;
			default:
				break;
		}
	}
} // namespace Ceniza
