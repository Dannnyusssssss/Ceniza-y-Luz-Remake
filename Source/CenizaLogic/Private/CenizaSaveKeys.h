#pragma once

#include "CoreMinimal.h"

/** Keys of the save text, shared by the writer and the reader. */
namespace Ceniza::SaveKeys
{
	inline const TCHAR* const Version = TEXT("version");
	inline const TCHAR* const Character = TEXT("character");
	inline const TCHAR* const Zone = TEXT("zone");
	inline const TCHAR* const Entry = TEXT("entry");
	inline const TCHAR* const Beacon = TEXT("beacon");
	inline const TCHAR* const Health = TEXT("health");
	inline const TCHAR* const Chests = TEXT("chests");
	inline const TCHAR* const Puzzles = TEXT("puzzles");
	inline const TCHAR* const Gates = TEXT("gates");
	inline const TCHAR* const Flags = TEXT("flags");
	inline const TCHAR* const Abilities = TEXT("abilities");
	inline const TCHAR* const Bosses = TEXT("bosses");
	inline const TCHAR* const Talismans = TEXT("equipped_talismans");
	inline const TCHAR* const End = TEXT("end");
	/** `item.<id>=count` */
	inline const TCHAR* const ItemPrefix = TEXT("item.");
	/** `bought.<shop row>=times` */
	inline const TCHAR* const BoughtPrefix = TEXT("bought.");
} // namespace Ceniza::SaveKeys
