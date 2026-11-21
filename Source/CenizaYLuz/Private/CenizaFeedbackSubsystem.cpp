#include "CenizaFeedbackSubsystem.h"

#include "CenizaSettingsSubsystem.h"
#include "HAL/PlatformTime.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaFeedback, Log, All);

void UCenizaFeedbackSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// The settings come first: the subsystem must exist before it listens to them.
	Collection.InitializeDependency<UCenizaSettingsSubsystem>();

	bTuningLoaded = CenizaBalance::LoadFeedbackTuning(Tuning);
	if (!bTuningLoaded)
	{
		// Without data there is no feedback at all: never a guessed flash or shake.
		Limiter.SetMaxPerWindow(0);
		UE_LOG(LogCenizaFeedback, Error, TEXT("Feedback numbers could not be read from DT_Balance: no flashes and no shake."));
	}
	else
	{
		Limiter.SetMaxPerWindow(Tuning.MaxFlashesPerSecond);
	}

	if (UCenizaSettingsSubsystem* Settings = GetGameInstance()->GetSubsystem<UCenizaSettingsSubsystem>())
	{
		Apply(Settings->GetSettings());
		Settings->OnSettingsChanged.AddUObject(this, &UCenizaFeedbackSubsystem::OnSettingsChanged);
	}
}

void UCenizaFeedbackSubsystem::Deinitialize()
{
	if (UCenizaSettingsSubsystem* Settings = GetGameInstance()->GetSubsystem<UCenizaSettingsSubsystem>())
	{
		Settings->OnSettingsChanged.RemoveAll(this);
	}
	Super::Deinitialize();
}

bool UCenizaFeedbackSubsystem::AuthorizeFlash()
{
	return Limiter.TryAuthorize(FPlatformTime::Seconds());
}

void UCenizaFeedbackSubsystem::OnSettingsChanged(const Ceniza::FSettings& Settings)
{
	Apply(Settings);
}

void UCenizaFeedbackSubsystem::Apply(const Ceniza::FSettings& Settings)
{
	Limiter.SetReduceFlashing(Settings.bReduceFlashing);
	bReduceMotion = Settings.bReduceMotion;
}
