#include "CenizaTextSubsystem.h"

#include "CenizaSettingsSubsystem.h"
#include "CenizaTextFormat.h"
#include "Engine/GameInstance.h"
#include "InputCoreTypes.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableCore.h"
#include "Internationalization/StringTableRegistry.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaText, Log, All);

namespace
{
	const TCHAR* const SubsystemTextsPath = TEXT("/Game/Data/ST_Texts.ST_Texts");
	const TCHAR* const KeyPrefix = TEXT("Key.");
	const TCHAR* const UnboundKey = TEXT("Settings.Rebind.Unbound");
} // namespace

bool UCenizaTextSubsystem::ReportMissing(const FName Key) const
{
	bool bAlready = false;
	Reported.Add(Key, &bAlready);
#if UE_BUILD_SHIPPING
	if (!bAlready)
	{
		UE_LOG(LogCenizaText, Warning, TEXT("Text key not found: %s."), *Key.ToString());
	}
	return false;
#else
	if (!bAlready)
	{
		UE_LOG(LogCenizaText, Error, TEXT("Text key not found: %s."), *Key.ToString());
	}
	return true;
#endif
}

FString UCenizaTextSubsystem::MissingMarker(const FName Key)
{
	return FString::Printf(TEXT("¡FALTA: %s!"), *Key.ToString());
}

const TCHAR* UCenizaTextSubsystem::GetTablePath()
{
	return SubsystemTextsPath;
}

void UCenizaTextSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Table = LoadObject<UStringTable>(nullptr, SubsystemTextsPath);
	if (!Table)
	{
		UE_LOG(LogCenizaText, Error, TEXT("Could not load the texts table %s: screens will show the text keys."), SubsystemTextsPath);
	}
}

bool UCenizaTextSubsystem::Has(const FName Key) const
{
	FString Source;
	return Table && Table->GetStringTable()->GetSourceString(FTextKey(Key.ToString()), Source);
}

FString UCenizaTextSubsystem::GetString(const FName Key) const
{
	FString Source;
	if (!Table || !Table->GetStringTable()->GetSourceString(FTextKey(Key.ToString()), Source))
	{
		// In development the gap is shown where the words should be; the released game leaves it empty.
		return ReportMissing(Key) ? MissingMarker(Key) : FString();
	}
	return Source;
}

FText UCenizaTextSubsystem::Get(const FName Key) const
{
	if (!Has(Key))
	{
		return ReportMissing(Key) ? FText::FromString(MissingMarker(Key)) : FText::FromName(Key);
	}
	return FText::FromStringTable(Table->GetStringTableId(), Key.ToString());
}

const Ceniza::FInputBindings& UCenizaTextSubsystem::CurrentBindings() const
{
	static const Ceniza::FInputBindings Defaults = Ceniza::MakeDefaultBindings();
	if (const UGameInstance* Instance = GetGameInstance())
	{
		if (const UCenizaSettingsSubsystem* Settings = Instance->GetSubsystem<UCenizaSettingsSubsystem>())
		{
			return Settings->GetSettings().Bindings;
		}
	}
	return Defaults;
}

FString UCenizaTextSubsystem::GetKeyLabel(const FString& EngineKeyName) const
{
	const FName TextKey(*(FString(KeyPrefix) + EngineKeyName));
	if (Has(TextKey))
	{
		return GetString(TextKey);
	}
	const FKey Key{FName(*EngineKeyName)};
	return Key.IsValid() ? Key.GetDisplayName(false).ToString() : EngineKeyName;
}

FText UCenizaTextSubsystem::Number(int64 Value) const
{
	return FText::AsCultureInvariant(Ceniza::FormatWhole(Value, GetString(TEXT("Format.GroupSeparator"))));
}

FText UCenizaTextSubsystem::GetWithKeys(const FName Key) const
{
	if (!Has(Key))
	{
		return Get(Key);
	}
	const FString Source = GetString(Key);
	const FString Unbound = GetString(UnboundKey);
	const FString Shown = Ceniza::FormatKeyHint(
		Key.ToString(), Source, CurrentBindings(), bUsingGamepad, [this](const FString& Name) { return GetKeyLabel(Name); }, Unbound);
	return FText::FromString(Shown);
}

FText UCenizaTextSubsystem::GetWithMarkers(const FName Key, const FString& MarkerName, const FString& MarkerValue) const
{
	const TArray<Ceniza::FMarkerValue> Values = {{MarkerName, MarkerValue}};
	return FText::FromString(Ceniza::ReplaceMarkers(GetString(Key), Values, GetString(UnboundKey)));
}
