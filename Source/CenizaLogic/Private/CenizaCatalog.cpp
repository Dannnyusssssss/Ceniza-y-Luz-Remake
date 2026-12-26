#include "CenizaCatalog.h"

namespace Ceniza
{
	namespace StoryFlags
	{
		const FName BladeTaken(TEXT("BladeTaken"));
		const FName GameCompleted(TEXT("GameCompleted"));
	} // namespace StoryFlags

	namespace AbilityIds
	{
		const FName Pulse(TEXT("Pulse"));
		const FName Dash(TEXT("Dash"));
	} // namespace AbilityIds

	namespace BossIds
	{
		const FName Guardian(TEXT("Guardian"));
	} // namespace BossIds

	namespace
	{
		template<typename TDef>
		const TDef* FindById(const TArray<TDef>& Defs, FName Id)
		{
			return Defs.FindByPredicate([Id](const TDef& Def) { return Def.Id == Id; });
		}
	} // namespace

	bool IsStoryFlag(FName Flag)
	{
		return Flag == StoryFlags::BladeTaken || Flag == StoryFlags::GameCompleted;
	}

	bool IsAbility(FName Id)
	{
		return Id == AbilityIds::Pulse || Id == AbilityIds::Dash;
	}

	bool IsBoss(FName Id)
	{
		return Id == BossIds::Guardian;
	}

	const FShrineDef* FGameCatalog::FindShrine(FName Id) const
	{
		return FindById(Shrines, Id);
	}

	const FBossRoomDef* FGameCatalog::FindBossRoom(FName Boss) const
	{
		return FindById(BossRooms, Boss);
	}

	const FItemDef* FGameCatalog::FindItem(FName Id) const
	{
		return FindById(Items, Id);
	}

	const FItemDef* FGameCatalog::FindItemOfType(EItemType Type) const
	{
		return Items.FindByPredicate([Type](const FItemDef& Def) { return Def.Type == Type; });
	}

	const FShopEntry* FGameCatalog::FindShopEntry(FName Id) const
	{
		return FindById(Shop, Id);
	}

	const FChestDef* FGameCatalog::FindChest(FName Id) const
	{
		return FindById(Chests, Id);
	}

	const FZoneDef* FGameCatalog::FindZone(FName Id) const
	{
		return FindById(Zones, Id);
	}

	const FBeaconDef* FGameCatalog::FindBeacon(FName Id) const
	{
		return FindById(Beacons, Id);
	}

	const FGateDef* FGameCatalog::FindGate(FName Id) const
	{
		return FindById(Gates, Id);
	}

	const FPuzzleDef* FGameCatalog::FindPuzzle(FName Id) const
	{
		return FindById(Puzzles, Id);
	}

	const FExitDef* FGameCatalog::FindExit(FName Id) const
	{
		return Exits.FindByPredicate([Id](const FExitDef& Def) { return Def.Id == Id; });
	}

	const FSignDef* FGameCatalog::FindSign(FName Id) const
	{
		return Signs.FindByPredicate([Id](const FSignDef& Def) { return Def.Id == Id; });
	}

	const FEnemyGroupDef* FGameCatalog::FindEnemyGroup(FName Id) const
	{
		return EnemyGroups.FindByPredicate([Id](const FEnemyGroupDef& Def) { return Def.Id == Id; });
	}
} // namespace Ceniza
