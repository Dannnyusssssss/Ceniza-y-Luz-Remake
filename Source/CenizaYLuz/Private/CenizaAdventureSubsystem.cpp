#include "CenizaAdventureSubsystem.h"

#include "CenizaSessionSubsystem.h"
#include "CenizaWorld.h"
#include "CenizaWorldData.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaAdventure, Log, All);

using namespace Ceniza;

namespace
{
#if !UE_BUILD_SHIPPING
	/** A save slot is a plain file name: letters, digits and underscore. */
	bool IsSlotName(const FString& Name)
	{
		constexpr int32 MaxSlotName = 32;
		if (Name.IsEmpty() || Name.Len() > MaxSlotName)
		{
			return false;
		}
		for (const TCHAR Char : Name)
		{
			if (!FChar::IsAlnum(Char) && Char != TEXT('_'))
			{
				return false;
			}
		}
		return true;
	}
#endif
} // namespace

void UCenizaAdventureSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const UCenizaSessionSubsystem* Session = Collection.InitializeDependency<UCenizaSessionSubsystem>();
	SavePath = CenizaSaveStorage::GetDefaultPath();
	bSaveAllowed = !(Session && Session->WasCharacterForced());

#if !UE_BUILD_SHIPPING
	FString Slot;
	if (FParse::Value(FCommandLine::Get(), TEXT("SaveSlot="), Slot))
	{
		if (IsSlotName(Slot))
		{
			SavePath = FPaths::GetPath(SavePath) / (Slot + TEXT(".sav"));
			bSaveAllowed = true;
		}
		else
		{
			UE_LOG(LogCenizaAdventure, Warning, TEXT("Ignoring -SaveSlot: letters, digits and underscore only."));
		}
	}
#endif
}

const FGameCatalog* UCenizaAdventureSubsystem::GetCatalog()
{
	if (!bCatalogTried)
	{
		bCatalogTried = true;
		bCatalogRead = CenizaWorldData::LoadCatalog(Catalog);
		if (!bCatalogRead)
		{
			UE_LOG(LogCenizaAdventure, Error, TEXT("The data of the adventure could not be read (see the errors above)."));
		}
	}
	return bCatalogRead ? &Catalog : nullptr;
}

FCenizaSaveLoadResult UCenizaAdventureSubsystem::ReadSave()
{
	const FGameCatalog* Rules = GetCatalog();
	return Rules ? CenizaSaveStorage::Load(SavePath, *Rules) : FCenizaSaveLoadResult();
}

void UCenizaAdventureSubsystem::UseCharacterOfProgress()
{
	UGameInstance* Instance = GetGameInstance();
	if (UCenizaSessionSubsystem* Session = Instance ? Instance->GetSubsystem<UCenizaSessionSubsystem>() : nullptr)
	{
		Session->SetCharacterId(Progress.Character);
	}
}

bool UCenizaAdventureSubsystem::StartNewGame(FName Character)
{
	const FGameCatalog* Rules = GetCatalog();
	if (!Rules)
	{
		return false;
	}
	Progress = NewProgress(*Rules, Character);
	bActive = true;
	PendingNotice = NAME_None;
	UseCharacterOfProgress();
	UE_LOG(LogCenizaAdventure, Log, TEXT("New game with %s."), *Character.ToString());
	if (!SaveGame())
	{
		PendingNotice = TEXT("World.AutosaveFailed");
	}
	return true;
}

bool UCenizaAdventureSubsystem::ContinueGame()
{
	const FCenizaSaveLoadResult Result = ReadSave();
	if (!Result.HasGame())
	{
		return false;
	}
	Progress = Result.Parse.Progress;
	const FGameCatalog* Rules = GetCatalog();
	if (Rules && LeaveMissingZone(Progress, *Rules, [](FName Zone) { return FPackageName::DoesPackageExist(MapPathForZone(Zone)); }))
	{
		UE_LOG(LogCenizaAdventure, Warning, TEXT("The saved zone has no level: back to a place that has one."));
	}
	bActive = true;
	PendingNotice = Result.NeedsWarning() ? FName(TEXT("Save.Repaired")) : FName();
	UseCharacterOfProgress();
	UE_LOG(LogCenizaAdventure, Log, TEXT("Game continued: %s in %s (%s)."), *Progress.Character.ToString(), *Progress.Place.Zone.ToString(),
		*Progress.Place.Entry.ToString());
	return true;
}

bool UCenizaAdventureSubsystem::EnsureGame(FName Character)
{
	if (bActive)
	{
		return true;
	}
	if (bSaveAllowed && ContinueGame())
	{
		return true;
	}
	return StartNewGame(Character);
}

bool UCenizaAdventureSubsystem::SaveGame()
{
	const FGameCatalog* Rules = GetCatalog();
	if (!Rules || !bActive)
	{
		return false;
	}
	if (!bSaveAllowed)
	{
		return true;
	}
	const bool bSaved = CenizaSaveStorage::Save(SavePath, Progress, *Rules);
	if (bSaved)
	{
		UE_LOG(LogCenizaAdventure, Log, TEXT("Game saved."));
	}
	else
	{
		UE_LOG(LogCenizaAdventure, Warning, TEXT("The game could not be saved."));
	}
	return bSaved;
}

bool UCenizaAdventureSubsystem::DeleteGame()
{
	bActive = false;
	Progress = FProgress();
	PendingNotice = NAME_None;
	return CenizaSaveStorage::Delete(SavePath);
}

FName UCenizaAdventureSubsystem::TakePendingNotice()
{
	const FName Notice = PendingNotice;
	PendingNotice = NAME_None;
	return Notice;
}

FString UCenizaAdventureSubsystem::MapPathForZone(FName Zone)
{
	return FString::Printf(TEXT("/Game/Maps/L_%s"), *Zone.ToString());
}

FName UCenizaAdventureSubsystem::ZoneOfWorld(const UWorld& World)
{
	// The editor's play window adds a prefix (UEDPIE_0_L_Lumbre).
	FString Name = UWorld::RemovePIEPrefix(World.GetMapName());
	Name = FPackageName::GetShortName(Name);
	const FGameCatalog* Rules = GetCatalog();
	if (!Rules || !Name.RemoveFromStart(TEXT("L_")))
	{
		return NAME_None;
	}
	const FName Zone(*Name);
	return Rules->FindZone(Zone) ? Zone : NAME_None;
}
