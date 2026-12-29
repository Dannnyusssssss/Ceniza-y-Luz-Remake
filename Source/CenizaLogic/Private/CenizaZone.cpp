#include "CenizaZone.h"

namespace Ceniza
{
	namespace
	{
		const FName SealItem(TEXT("SealLight"));

		FZoneMessage Message(const TCHAR* Key)
		{
			FZoneMessage Out;
			Out.Key = FName(Key);
			return Out;
		}

		FZoneMessage Message(const TCHAR* Key, int32 First)
		{
			FZoneMessage Out = Message(Key);
			Out.Numbers.Add(First);
			return Out;
		}
	} // namespace

	FZoneMessage DescribeChest(const FGrantResult& Grant, const FProgress& Progress, const FGameCatalog& Catalog)
	{
		if (Grant.Status != EChestStatus::Opened)
		{
			return FZoneMessage();
		}
		switch (Grant.Type)
		{
			case EItemType::Currency:
				return Message(TEXT("World.Chest.Sparks"), Grant.Added);
			case EItemType::Temple:
				return Grant.Added > 0 ? Message(TEXT("World.Chest.Temple"), TempleLevel(Progress, Catalog))
									   : Message(TEXT("World.Chest.TempleFull"));
			case EItemType::HeartFragment:
			{
				if (Grant.bHeartGained)
				{
					return Message(TEXT("World.Chest.Heart"));
				}
				const int32 PerHeart = FMath::Max(Catalog.Economy.FragmentsPerHeart, 1);
				FZoneMessage Out = Message(TEXT("World.Chest.Fragment"), Progress.Inventory.Count(Grant.Item) % PerHeart);
				Out.Numbers.Add(PerHeart);
				return Out;
			}
			case EItemType::Potion:
				if (Grant.SparksInstead > 0)
				{
					return Message(TEXT("World.Chest.PotionFull"));
				}
				return Grant.Added == 1 ? Message(TEXT("World.Chest.PotionOne")) : Message(TEXT("World.Chest.PotionMany"), Grant.Added);
			case EItemType::Key:
			{
				// The key's text follows its name: Inventory.KeyName.X has World.Chest.Key.X.
				const FItemDef* Item = Catalog.FindItem(Grant.Item);
				FString Name = Item ? Item->NameKey.ToString() : FString();
				int32 Dot = INDEX_NONE;
				if (Name.FindLastChar(TEXT('.'), Dot))
				{
					Name.RightChopInline(Dot + 1);
				}
				return Message(*(TEXT("World.Chest.Key.") + Name));
			}
			case EItemType::Special:
			{
				const FItemDef* Item = Catalog.FindItem(Grant.Item);
				if (!Item)
				{
					return FZoneMessage();
				}
				FZoneMessage Out = Message(TEXT("World.Chest.Talisman"));
				Out.Name = Item->NameKey;
				return Out;
			}
			default:
				return FZoneMessage();
		}
	}

	FName PromptTextFor(const FInteractable& Item, const FProgress& Progress, const FGameCatalog& Catalog)
	{
		switch (Item.Kind)
		{
			case EInteractKind::Npc:
				return TEXT("Prompt.Talk");
			case EInteractKind::Chest:
				return TEXT("Prompt.Chest");
			case EInteractKind::Beacon:
				return TEXT("Prompt.Beacon");
			case EInteractKind::Altar:
				return TEXT("Prompt.Altar");
			case EInteractKind::Sign:
				return TEXT("Prompt.Sign");
			case EInteractKind::Switch:
				return TEXT("Prompt.SwitchStone");
			case EInteractKind::Block:
				return TEXT("Prompt.Block");
			case EInteractKind::Reset:
				return TEXT("Prompt.Reset");
			case EInteractKind::Shrine:
				return Item.Ability == AbilityIds::Dash ? TEXT("Prompt.Shrine.Dash") : TEXT("Prompt.Shrine.Pulse");
			case EInteractKind::Gate:
			{
				const FGateDef* Gate = Catalog.FindGate(Item.Id);
				if (Gate && Gate->Kind == EGateKind::Key && Progress.Inventory.Count(Gate->Target) > 0)
				{
					return Gate->Target == SealItem ? TEXT("Prompt.GateSeal") : TEXT("Prompt.GateKey");
				}
				return TEXT("Prompt.Gate");
			}
		}
		return NAME_None;
	}

	FName GateLockedText(const FGateDef& Gate)
	{
		switch (Gate.Kind)
		{
			case EGateKind::Flag:
				return TEXT("World.GateLocked.Flag");
			case EGateKind::Puzzle:
				return TEXT("World.GateLocked.Puzzle");
			case EGateKind::Key:
				return TEXT("World.GateLocked.Key");
			case EGateKind::Shatter:
				return TEXT("World.GateLocked.Shatter");
			case EGateKind::Boss:
				return TEXT("World.GateLocked.Boss");
			case EGateKind::Sealed:
				// The data says what this way tells.
				return Gate.Target;
		}
		return NAME_None;
	}

	FName GateOpenText(const FGateDef& Gate)
	{
		if (Gate.Kind == EGateKind::Shatter)
		{
			return TEXT("World.GateShattered");
		}
		return Gate.Kind == EGateKind::Key && Gate.Target == SealItem ? TEXT("World.MistOpen") : TEXT("World.GateOpen");
	}

	bool IsVendor(const FGameCatalog& Catalog, FName Npc)
	{
		return Catalog.Shop.ContainsByPredicate([Npc](const FShopEntry& Entry) { return Entry.Vendor == Npc; });
	}

	FVector2D GroupPosition(const FVector2D& Centre, double Spread, int32 Index, int32 Count, double& OutYaw)
	{
		// The turn of the ring depends on where it is (as in the web game), so the groups do not all look the same.
		OutYaw = (static_cast<double>(Index) / FMath::Max(Count, 1)) * UE_DOUBLE_TWO_PI + Centre.X / 100.0;
		return Centre + FVector2D(FMath::Cos(OutYaw), FMath::Sin(OutYaw)) * Spread;
	}
} // namespace Ceniza
