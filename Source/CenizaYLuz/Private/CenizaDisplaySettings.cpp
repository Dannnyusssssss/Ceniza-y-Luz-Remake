#include "CenizaDisplaySettings.h"

#include "CenizaColorVision.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaDisplay, Log, All);

namespace
{
	bool bAppliedAtStart = false;

	/** True if the command line asks for its own window or quality (development builds only). */
	bool CommandLineOverrides()
	{
#if UE_BUILD_SHIPPING
		return false;
#else
		const TCHAR* Line = FCommandLine::Get();
		int32 Ignored = 0;
		return FParse::Param(Line, TEXT("ForceRes")) || FParse::Param(Line, TEXT("Windowed")) || FParse::Param(Line, TEXT("Fullscreen")) ||
			   FParse::Value(Line, TEXT("ResX="), Ignored) || FParse::Value(Line, TEXT("ResY="), Ignored);
#endif
	}
} // namespace

::EWindowMode::Type CenizaDisplay::ToEngineWindowMode(Ceniza::EWindowMode Mode)
{
	switch (Mode)
	{
		case Ceniza::EWindowMode::Fullscreen:
			return ::EWindowMode::Fullscreen;
		case Ceniza::EWindowMode::Windowed:
			return ::EWindowMode::Windowed;
		default:
			return ::EWindowMode::WindowedFullscreen;
	}
}

TArray<FIntPoint> CenizaDisplay::GetAvailableResolutions()
{
	TArray<FIntPoint> Resolutions;
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
	return Resolutions;
}

void CenizaDisplay::Apply(const Ceniza::FSettings& Settings)
{
	if (GIsEditor || IsRunningCommandlet() || !GEngine || !GEngine->GameViewport)
	{
		return;
	}
	UGameUserSettings* User = GEngine->GetGameUserSettings();
	if (!User)
	{
		UE_LOG(LogCenizaDisplay, Warning, TEXT("No game user settings: the graphics settings were saved but not applied."));
		return;
	}

	const Ceniza::FSettings Safe = Ceniza::SanitizeSettings(Settings);
	User->SetOverallScalabilityLevel(Safe.Quality);
	User->SetScreenResolution(FIntPoint(Safe.ResolutionWidth, Safe.ResolutionHeight));
	User->SetFullscreenMode(ToEngineWindowMode(Safe.WindowMode));
	User->SetVSyncEnabled(Safe.bVSync);
	User->SetFrameRateLimit(static_cast<float>(Safe.FpsLimit));
	User->ApplySettings(false);
	UE_LOG(LogCenizaDisplay, Log, TEXT("Graphics applied: quality %d, %dx%d, window mode %d, V-Sync %s, cap %d."), Safe.Quality,
		Safe.ResolutionWidth, Safe.ResolutionHeight, static_cast<int32>(Safe.WindowMode), Safe.bVSync ? TEXT("on") : TEXT("off"),
		Safe.FpsLimit);
}

bool CenizaDisplay::ApplyAtStart(const Ceniza::FSettings& Settings)
{
	if (bAppliedAtStart)
	{
		return false;
	}
	bAppliedAtStart = true;
	bool bApplied = false;
	if (CommandLineOverrides())
	{
		UE_LOG(LogCenizaDisplay, Log, TEXT("The command line sets the window: the saved graphics settings are not applied at start."));
	}
	else
	{
		Apply(Settings);
		bApplied = true;
	}
	// The colour filter is not a window setting. Last, so that in development builds `-ColorBlind=` wins over the saved mode.
	CenizaColorVision::Apply(CenizaColorVision::ResolveStartMode(Ceniza::SanitizeSettings(Settings).Colorblind));
	return bApplied;
}
