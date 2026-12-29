#include "CenizaZoneSubsystem.h"

#include "CenizaAbilityEffects.h"
#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaWorld.h"

using namespace Ceniza;

/* What the interaction key does, the shop, the potion and the talismans. The rules are CenizaLogic's. */

bool UCenizaZoneSubsystem::Interact(FCenizaZonePanelRequest& Out)
{
	const ACenizaPlayerCharacter* Character = Hero.Get();
	if (Phase != EPhase::Running || !Character || Character->IsDefeated() || IsTravelling())
	{
		return false;
	}
	const FVector Location = Character->GetActorLocation();
	const int32 Index = FindInteractable(Items, FVector2D(Location.X, Location.Y), Catalog->Interact, Adventure->GetProgress());
	if (Index == INDEX_NONE)
	{
		return false;
	}
	const FInteractable Item = Items[Index];
	Out = FCenizaZonePanelRequest();
	Out.Who = Item.Id;
	switch (Item.Kind)
	{
		case EInteractKind::Npc:
			DialogueFor(Adventure->GetProgress(), *Catalog, Item.Id, Out.Lines);
			Out.bOpensShop = IsVendor(*Catalog, Item.Id);
			Out.Kind = Out.Lines.IsEmpty() ? ECenizaZonePanel::Shop : ECenizaZonePanel::Dialogue;
			return !Out.Lines.IsEmpty() || Out.bOpensShop;
		case EInteractKind::Sign:
		{
			const FSignDef* Sign = Catalog->FindSign(Item.Id);
			if (!Sign)
			{
				return false;
			}
			Out.Kind = ECenizaZonePanel::Sign;
			Out.TextKey = Sign->TextKey;
			return true;
		}
		case EInteractKind::Chest:
			UseChest(Index);
			break;
		case EInteractKind::Beacon:
			UseBeacon(Item.Id);
			break;
		case EInteractKind::Altar:
			TakeBlade(Index);
			break;
		case EInteractKind::Gate:
			UseKeyGate(Item.Id);
			break;
		case EInteractKind::Switch:
			UseSwitch(Item.Puzzle, Item.Id);
			break;
		case EInteractKind::Block:
			PushBlockPiece(Index);
			break;
		case EInteractKind::Reset:
			ResetBlocks(Item.Puzzle);
			break;
		case EInteractKind::Shrine:
			UseShrine(Index);
			break;
		default:
			break;
	}
	UpdatePrompt();
	return false;
}

void UCenizaZoneSubsystem::Autosave()
{
	const ACenizaPlayerCharacter* Character = Hero.Get();
	if (Character && !Character->IsDefeated())
	{
		SyncHealth(Adventure->GetProgress(), Character->GetHealth());
	}
	if (!Adventure->SaveGame())
	{
		Say(TEXT("World.AutosaveFailed"));
	}
}

void UCenizaZoneSubsystem::UseChest(int32 Index)
{
	FProgress& Progress = Adventure->GetProgress();
	const FGrantResult Grant = OpenChest(Progress, *Catalog, Items[Index].Id);
	if (Grant.Status != EChestStatus::Opened)
	{
		return;
	}
	if (AActor* Chest = Pieces[Index].Actor.Get())
	{
		OpenChestLid(*Chest, true);
	}
	RefreshHero(Grant.bHeartGained);
	Say(DescribeChest(Grant, Progress, *Catalog));
	Autosave();
}

void UCenizaZoneSubsystem::UseBeacon(FName Id)
{
	const ACenizaPlayerCharacter* Character = Hero.Get();
	const FRestResult Result = RestAtBeacon(Adventure->GetProgress(), *Catalog, Id, Character->GetHealth().GetQuarters());
	if (!Result.bRested)
	{
		return;
	}
	RefreshHero(true);
	if (ACenizaPlayerCharacter* Rested = Hero.Get())
	{
		Rested->RestKit();
	}
	if (Result.bResetEnemies && Enemies)
	{
		Enemies->ResetRoaming();
	}
	const bool bSaved = !Result.bSave || Adventure->SaveGame();
	Say(bSaved ? TEXT("World.RestSaved") : TEXT("World.RestFailed"));
	if (Result.bFirstBeacon)
	{
		Say(TEXT("World.FirstBeacon"));
	}
}

void UCenizaZoneSubsystem::TakeBlade(int32 Index)
{
	TArray<FName> Opened;
	if (!SetStoryFlag(Adventure->GetProgress(), *Catalog, StoryFlags::BladeTaken, Opened))
	{
		return;
	}
	if (AActor* Blade = Pieces[Index].Actor.Get())
	{
		Blade->SetActorHiddenInGame(true);
	}
	RefreshHero(false);
	for (const FName Gate : Opened)
	{
		OpenGate(Gate, true);
	}
	Say(TEXT("World.BladeTaken"));
	Autosave();
}

void UCenizaZoneSubsystem::UseShrine(int32 Index)
{
	const FName Ability = Items[Index].Ability;
	TArray<FName> Opened;
	if (!LearnAbility(Adventure->GetProgress(), *Catalog, Ability, Opened))
	{
		return;
	}
	Effects->SetLit(Items[Index].Id, false);
	for (const FName Gate : Opened)
	{
		OpenGate(Gate, true);
	}
	// The message names the key or button the player really has for it.
	Say(Ability == AbilityIds::Dash ? TEXT("World.AbilityLearned.Dash") : TEXT("World.AbilityLearned.Pulse"));
	Autosave();
}

void UCenizaZoneSubsystem::UseKeyGate(FName Id)
{
	const FGateDef* Gate = Catalog->FindGate(Id);
	if (!Gate)
	{
		return;
	}
	switch (UseGate(Adventure->GetProgress(), *Catalog, Id))
	{
		case EGateUse::Opened:
			OpenGate(Id, true);
			Say(GateOpenText(*Gate));
			Autosave();
			break;
		case EGateUse::Locked:
			Say(GateLockedText(*Gate));
			break;
		default:
			break;
	}
}

int32 UCenizaZoneSubsystem::GetSparks() const
{
	return Phase != EPhase::Off && Adventure && Catalog ? Ceniza::GetSparks(Adventure->GetProgress(), *Catalog) : 0;
}

void UCenizaZoneSubsystem::GetOffers(FName Vendor, TArray<FShopOffer>& Out) const
{
	Out.Reset();
	if (Phase == EPhase::Running)
	{
		ListOffers(Adventure->GetProgress(), *Catalog, Vendor, Out);
	}
}

int32 UCenizaZoneSubsystem::BuyEntry(FName Entry, int32 Quantity)
{
	const int32 Bought = Phase == EPhase::Running ? BuyUpTo(Adventure->GetProgress(), *Catalog, Entry, Quantity) : 0;
	if (Bought > 0)
	{
		RefreshHero(false);
		Autosave();
	}
	return Bought;
}

int32 UCenizaZoneSubsystem::SellItem(FName Item, int32 Quantity)
{
	const int32 Sold = Phase == EPhase::Running ? SellUpTo(Adventure->GetProgress(), *Catalog, Item, Quantity) : 0;
	if (Sold > 0)
	{
		Autosave();
	}
	return Sold;
}

FName UCenizaZoneSubsystem::DrinkPotion()
{
	ACenizaPlayerCharacter* Character = Hero.Get();
	if (Phase != EPhase::Running || !Character)
	{
		return NAME_None;
	}
	FProgress& Progress = Adventure->GetProgress();
	TArray<FLogicEvent> Events;
	if (UsePotion(Progress, *Catalog, Character->GetMutableHealth(), 0, Events))
	{
		SyncHealth(Progress, Character->GetHealth());
		return TEXT("Inventory.Drunk");
	}
	const FItemDef* Potion = Catalog->FindItemOfType(EItemType::Potion);
	return !Potion || Progress.Inventory.Count(Potion->Id) <= 0 ? TEXT("Inventory.NoPotions") : TEXT("Inventory.FullLife");
}

ETalismanResult UCenizaZoneSubsystem::KeepTalismans(ETalismanResult Result)
{
	if (Result == ETalismanResult::Ok)
	{
		RefreshHero(false);
		Autosave();
	}
	return Result;
}

bool UCenizaZoneSubsystem::IsHeroMidAttack() const
{
	const ACenizaPlayerCharacter* Character = Hero.Get();
	return Character && Character->IsMidAttack();
}

ETalismanResult UCenizaZoneSubsystem::EquipTalisman(FName Item)
{
	return Phase == EPhase::Running ? KeepTalismans(Ceniza::EquipTalisman(Adventure->GetProgress(), *Catalog, Item, IsHeroMidAttack()))
									: ETalismanResult::Unknown;
}

ETalismanResult UCenizaZoneSubsystem::UnequipTalisman(FName Item)
{
	return Phase == EPhase::Running ? KeepTalismans(Ceniza::UnequipTalisman(Adventure->GetProgress(), Item, IsHeroMidAttack()))
									: ETalismanResult::Unknown;
}

ETalismanResult UCenizaZoneSubsystem::ReplaceTalisman(FName Worn, FName Item)
{
	return Phase == EPhase::Running
			   ? KeepTalismans(Ceniza::ReplaceTalisman(Adventure->GetProgress(), *Catalog, Worn, Item, IsHeroMidAttack()))
			   : ETalismanResult::Unknown;
}

TConstArrayView<FName> UCenizaZoneSubsystem::GetEquippedTalismans() const
{
	return Phase == EPhase::Running ? TConstArrayView<FName>(Adventure->GetProgress().Talismans) : TConstArrayView<FName>();
}

int32 UCenizaZoneSubsystem::GetTalismanSlots() const
{
	return Phase == EPhase::Running ? Catalog->Talismans.Slots : 0;
}
