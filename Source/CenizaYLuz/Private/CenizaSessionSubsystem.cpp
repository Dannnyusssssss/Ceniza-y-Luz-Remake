#include "CenizaSessionSubsystem.h"

#include "CenizaCharacterAssets.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaSession, Log, All);

void UCenizaSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	CharacterId = FName(CenizaCharacterAssets::DefaultCharacterId);

#if !UE_BUILD_SHIPPING
	FString Requested;
	if (FParse::Value(FCommandLine::Get(), TEXT("Character="), Requested))
	{
		if (!SetCharacterId(FName(*Requested)))
		{
			UE_LOG(LogCenizaSession, Warning, TEXT("Ignoring -Character=%s: it is not a character of DT_Characters."), *Requested);
		}
		else
		{
			bForcedByCommandLine = true;
		}
	}
#endif
	UE_LOG(LogCenizaSession, Log, TEXT("Character for this session: %s."), *CharacterId.ToString());
}

bool UCenizaSessionSubsystem::SetCharacterId(FName NewCharacterId)
{
	FName Canonical;
	if (!CenizaCharacterAssets::ResolveCharacterId(NewCharacterId, Canonical))
	{
		return false;
	}
	CharacterId = Canonical;
	return true;
}
