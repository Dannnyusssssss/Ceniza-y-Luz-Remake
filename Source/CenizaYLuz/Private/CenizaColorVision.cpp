#include "CenizaColorVision.h"

#include "Framework/Application/SlateApplication.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Rendering/SlateRenderer.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaColorVision, Log, All);

EColorVisionDeficiency CenizaColorVision::ToEngineDeficiency(Ceniza::EColorblindMode Mode)
{
	switch (Mode)
	{
		case Ceniza::EColorblindMode::Deuteranopia:
			return EColorVisionDeficiency::Deuteranope;
		case Ceniza::EColorblindMode::Protanopia:
			return EColorVisionDeficiency::Protanope;
		case Ceniza::EColorblindMode::Tritanopia:
			return EColorVisionDeficiency::Tritanope;
		default:
			return EColorVisionDeficiency::NormalVision;
	}
}

int32 CenizaColorVision::ResolveSeverity()
{
#if UE_BUILD_SHIPPING
	return DefaultSeverity;
#else
	int32 Override = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("ColorBlindSeverity="), Override) && Override >= 1 && Override <= 10)
	{
		return Override;
	}
	return DefaultSeverity;
#endif
}

bool CenizaColorVision::Apply(Ceniza::EColorblindMode Mode)
{
	if (GIsEditor || IsRunningCommandlet() || !FSlateApplication::IsInitialized())
	{
		return false;
	}
	FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer();
	if (!Renderer)
	{
		return false;
	}
	// Correct the deficiency; do not show what the deficiency looks like.
	Renderer->SetColorVisionDeficiencyType(ToEngineDeficiency(Mode), ResolveSeverity(), true, false);
	UE_LOG(LogCenizaColorVision, Log, TEXT("Colour-blind filter: mode %d."), static_cast<int32>(Mode));
	return true;
}

Ceniza::EColorblindMode CenizaColorVision::ResolveStartMode(Ceniza::EColorblindMode Saved)
{
#if UE_BUILD_SHIPPING
	return Saved;
#else
	int32 Override = 0;
	const TCHAR* Line = FCommandLine::Get();
	if (FParse::Value(Line, TEXT("ColorBlind="), Override))
	{
		const Ceniza::TSettingRange<int32>& Range = Ceniza::SettingsLimits::Colorblind;
		if (Override >= Range.Min && Override <= Range.Max)
		{
			return static_cast<Ceniza::EColorblindMode>(Override);
		}
		UE_LOG(LogCenizaColorVision, Warning, TEXT("-ColorBlind=%d is out of range and is ignored."), Override);
	}
	return Saved;
#endif
}
