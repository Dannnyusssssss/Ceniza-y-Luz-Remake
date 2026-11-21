#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include "CenizaBalance.h"
#include "CenizaFlashLimiter.h"
#include "CenizaSettings.h"

#include "CenizaFeedbackSubsystem.generated.h"

/**
 * The one gate for hit feedback that could bother a player: every flash asks AuthorizeFlash (at most 3 per second, none with
 * "Reduce flashing") and the camera shake reads GetShake, which is empty with "Reduce motion". It follows the settings by
 * itself. The numbers come from DT_Balance (group Feedback).
 */
UCLASS()
class CENIZAYLUZ_API UCenizaFeedbackSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** True if a flash may be shown now (it is recorded as shown). The real-time clock is the limiter's time. */
	bool AuthorizeFlash();

	/** Same with an injected clock (tests). */
	bool AuthorizeFlashAt(double NowSeconds) { return Limiter.TryAuthorize(NowSeconds); }

	const FCenizaFeedbackTuning& GetTuning() const { return Tuning; }

	bool IsReduceMotion() const { return bReduceMotion; }

	bool IsReduceFlashing() const { return Limiter.IsReduceFlashing(); }

	bool IsReady() const { return bTuningLoaded; }

private:
	void OnSettingsChanged(const Ceniza::FSettings& Settings);
	void Apply(const Ceniza::FSettings& Settings);

	Ceniza::FFlashLimiter Limiter;
	FCenizaFeedbackTuning Tuning;
	bool bReduceMotion = false;
	bool bTuningLoaded = false;
};
