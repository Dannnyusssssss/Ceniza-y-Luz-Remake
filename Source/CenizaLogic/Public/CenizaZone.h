#pragma once

#include "CoreMinimal.h"

#include "CenizaCatalog.h"
#include "CenizaEconomy.h"

namespace Ceniza
{
	/*
	 * Rules of walking through a zone that only turn state into what to show or where to put things. Text keys are the
	 * ones of ST_Texts.
	 */

	/** A message: its text key and what goes into {0}, {1}. */
	struct FZoneMessage
	{
		FName Key;
		TArray<int32, TInlineAllocator<2>> Numbers;
		/** Text key of a name for {0}; a message has a name or numbers, never both. */
		FName Name;
	};

	/** What to tell the player after opening a chest. Key is NAME_None if nothing came out. */
	CENIZALOGIC_API FZoneMessage DescribeChest(const FGrantResult& Grant, const FProgress& Progress, const FGameCatalog& Catalog);

	/** The line of the interaction prompt for a thing. */
	CENIZALOGIC_API FName PromptTextFor(const FInteractable& Item, const FProgress& Progress, const FGameCatalog& Catalog);

	/** Why a gate does not open. */
	CENIZALOGIC_API FName GateLockedText(const FGateDef& Gate);

	/** What is said when a gate opens. */
	CENIZALOGIC_API FName GateOpenText(const FGateDef& Gate);

	/** True if the villager also sells something. */
	CENIZALOGIC_API bool IsVendor(const FGameCatalog& Catalog, FName Npc);

	/** Where the enemy Index of Count stands, in a ring around its group. OutYaw (radians) looks outwards. */
	CENIZALOGIC_API FVector2D GroupPosition(const FVector2D& Centre, double Spread, int32 Index, int32 Count, double& OutYaw);
} // namespace Ceniza
