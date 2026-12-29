#include "CenizaZoneSubsystem.h"

#include "CenizaAbilityEffects.h"
#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaCombatSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaSessionSubsystem.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTextFormat.h"
#include "CenizaTravelRules.h"
#include "CenizaTravelSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaZone, Log, All);

using namespace Ceniza;

namespace
{
	/** Messages that can wait for the HUD; the oldest is dropped beyond it. */
	constexpr int32 MaxWaitingMessages = 4;
} // namespace

bool UCenizaZoneSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UCenizaZoneSubsystem::Deinitialize()
{
	StopZone();
	Super::Deinitialize();
}

TStatId UCenizaZoneSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCenizaZoneSubsystem, STATGROUP_Tickables);
}

bool UCenizaZoneSubsystem::StartZone(ACenizaPlayerCharacter& InHero)
{
	StopZone();
	const UWorld* World = GetWorld();
	const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
	Adventure = Instance ? Instance->GetSubsystem<UCenizaAdventureSubsystem>() : nullptr;
	Journeys = Instance ? Instance->GetSubsystem<UCenizaTravelSubsystem>() : nullptr;
	if (!Adventure)
	{
		return false;
	}
	ZoneId = Adventure->ZoneOfWorld(*World);
	Catalog = Adventure->GetCatalog();
	const UCenizaSessionSubsystem* Session = Instance->GetSubsystem<UCenizaSessionSubsystem>();
	if (ZoneId.IsNone() || !Catalog || !Session || !Adventure->EnsureGame(Session->GetCharacterId()))
	{
		return false;
	}
	Hero = &InHero;
	// The character may not have begun play yet: the pieces are set up on the first tick after it has.
	Phase = EPhase::Waiting;
	return true;
}

void UCenizaZoneSubsystem::StopZone()
{
	if (SparksHandle.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			if (UCenizaCombatSubsystem* Combat = World->GetSubsystem<UCenizaCombatSubsystem>())
			{
				Combat->OnSparksDropped.Remove(SparksHandle);
			}
		}
		SparksHandle.Reset();
	}
	Phase = EPhase::Off;
	bPractice = false;
	StopBoss();
	StopAbilities();
	Items.Reset();
	Pieces.Reset();
	Puzzles.Reset();
	Exits.Reset();
	Gates.Reset();
	Entries.Reset();
	Tweens.Reset();
	Messages.Reset();
	Sparks.Reset();
	SparkActors.Reset();
	Prompt = FCenizaZonePrompt();
	Hero.Reset();
}

void UCenizaZoneSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const ACenizaPlayerCharacter* Character = Hero.Get();
	if (!Character)
	{
		return;
	}
	if (bPractice)
	{
		if (Effects)
		{
			Effects->Advance(DeltaTime);
		}
		return;
	}
	if (Phase == EPhase::Waiting)
	{
		if (Character->HasActorBegunPlay())
		{
			Setup();
		}
		return;
	}
	if (Phase != EPhase::Running)
	{
		return;
	}
	AdvanceTweens(DeltaTime);
	AdvanceSparks(DeltaTime);
	if (Effects)
	{
		Effects->Advance(DeltaTime);
	}
	// On the way to another zone nothing is offered and no exit is taken.
	if (IsTravelling())
	{
		Prompt = FCenizaZonePrompt();
		return;
	}
	CheckExits();
	if (!IsTravelling())
	{
		UpdatePrompt();
	}
}

void UCenizaZoneSubsystem::UpdatePrompt()
{
	FCenizaZonePrompt Next;
	const ACenizaPlayerCharacter* Character = Hero.Get();
	if (Character && !Character->IsDefeated())
	{
		const FVector Location = Character->GetActorLocation();
		const int32 Index = FindInteractable(Items, FVector2D(Location.X, Location.Y), Catalog->Interact, Adventure->GetProgress());
		if (Index != INDEX_NONE)
		{
			Next.Key = PromptTextFor(Items[Index], Adventure->GetProgress(), *Catalog);
			Next.ArgKey = Pieces[Index].PromptArg;
		}
		else if (const FExitDef* Exit =
					 FindExitNear(Adventure->GetProgress(), *Catalog, ZoneId, FVector2D(Location.X, Location.Y), ExitHintRange))
		{
			// With nothing to use in reach, an open exit says where it leads.
			if (const FZoneDef* Zone = Catalog->FindZone(Exit->ToZone))
			{
				Next.Key = TEXT("Travel.GoTo");
				Next.ArgKey = PlaceFormKey(Zone->NameKey, EPlaceForm::To);
				Next.bPlain = true;
			}
		}
	}
	Prompt = Next;
}

void UCenizaZoneSubsystem::Say(FName Key)
{
	FZoneMessage Message;
	Message.Key = Key;
	Say(Message);
}

void UCenizaZoneSubsystem::Say(const FZoneMessage& Message)
{
	if (Message.Key.IsNone())
	{
		return;
	}
	if (Messages.Num() >= MaxWaitingMessages)
	{
		Messages.RemoveAt(0);
	}
	Messages.Add(Message);
	UE_LOG(LogCenizaZone, Log, TEXT("Message: %s."), *Message.Key.ToString());
}

bool UCenizaZoneSubsystem::PopMessage(FZoneMessage& Out)
{
	if (Messages.IsEmpty())
	{
		return false;
	}
	Out = Messages[0];
	Messages.RemoveAt(0);
	return true;
}

int32 UCenizaZoneSubsystem::FindPiece(EInteractKind Kind, FName Id) const
{
	return Items.IndexOfByPredicate([Kind, Id](const FInteractable& Item) { return Item.Kind == Kind && Item.Id == Id; });
}

UCenizaZoneSubsystem::FZonePuzzle* UCenizaZoneSubsystem::FindPuzzle(FName Id)
{
	return Puzzles.FindByPredicate([Id](const FZonePuzzle& Puzzle) { return Puzzle.Def->Id == Id; });
}

void UCenizaZoneSubsystem::RefreshHero(bool bRestoreHealth)
{
	ACenizaPlayerCharacter* Character = Hero.Get();
	if (!Character)
	{
		return;
	}
	if (bRestoreHealth)
	{
		RestoreHealth(Adventure->GetProgress(), *Catalog, Character->GetMutableHealth());
	}
	Character->ApplyAdventureGear(Adventure->GetProgress(), *Catalog);
}

bool UCenizaZoneSubsystem::IsReduceMotion() const
{
	const UGameInstance* Instance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UCenizaSettingsSubsystem* Settings = Instance ? Instance->GetSubsystem<UCenizaSettingsSubsystem>() : nullptr;
	return Settings && Settings->GetSettings().bReduceMotion;
}
