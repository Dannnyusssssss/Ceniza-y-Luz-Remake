#include "CenizaAmbientSubsystem.h"

#include "CenizaSettingsSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaAmbient, Log, All);

const FName UCenizaAmbientSubsystem::ReduceFlickerName(TEXT("ReduceFlicker"));
const FName UCenizaAmbientSubsystem::ReduceMotionName(TEXT("ReduceMotion"));

const TCHAR* UCenizaAmbientSubsystem::GetCollectionPath()
{
	return TEXT("/Game/Materials/Env/MPC_Ambient.MPC_Ambient");
}

bool UCenizaAmbientSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UCenizaAmbientSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Collection = LoadObject<UMaterialParameterCollection>(nullptr, GetCollectionPath());
	const UGameInstance* Instance = InWorld.GetGameInstance();
	UCenizaSettingsSubsystem* Settings = Instance ? Instance->GetSubsystem<UCenizaSettingsSubsystem>() : nullptr;
	if (!Collection || !Settings)
	{
		UE_LOG(LogCenizaAmbient, Warning, TEXT("MPC_Ambient or the settings are missing: the scenery keeps its movement."));
		return;
	}
	Write(Settings->GetSettings());
	SettingsHandle = Settings->OnSettingsChanged.AddUObject(this, &UCenizaAmbientSubsystem::Write);
}

void UCenizaAmbientSubsystem::Deinitialize()
{
	const UGameInstance* Instance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	UCenizaSettingsSubsystem* Settings = Instance ? Instance->GetSubsystem<UCenizaSettingsSubsystem>() : nullptr;
	if (Settings && SettingsHandle.IsValid())
	{
		Settings->OnSettingsChanged.Remove(SettingsHandle);
	}
	SettingsHandle.Reset();
	Super::Deinitialize();
}

void UCenizaAmbientSubsystem::Write(const Ceniza::FSettings& Settings)
{
	UKismetMaterialLibrary::SetScalarParameterValue(GetWorld(), Collection, ReduceFlickerName, Settings.bReduceFlashing ? 1.0f : 0.0f);
	UKismetMaterialLibrary::SetScalarParameterValue(GetWorld(), Collection, ReduceMotionName, Settings.bReduceMotion ? 1.0f : 0.0f);
}
