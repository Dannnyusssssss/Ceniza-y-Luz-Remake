#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	struct FProgress;

	/** What the player can use. */
	enum class EInteractKind : uint8
	{
		Npc,
		Chest,
		Beacon,
		/** The shrine with the Blade of Light. */
		Altar,
		Gate,
		Sign,
		Switch,
		Block,
		/** The button that puts the blocks back. */
		Reset,
		/** A shrine that teaches an ability. */
		Shrine,
	};

	/** Reach of the interaction key (Data/Balance.csv, group Interact), in cm. */
	struct FInteractRules
	{
		double Reach = 0.0;
		double ExtraReach = 0.0;
		/** Share of Reach added to half the width of a gate. */
		double GateReachFactor = 0.0;
		/** Share of Reach added to half a cell for a block. */
		double BlockReachFactor = 0.0;
		double AltarExtraReach = 0.0;
	};

	/** One usable thing of the zone, as the game layer lists it. */
	struct FInteractable
	{
		EInteractKind Kind = EInteractKind::Sign;
		/** Id of the npc, chest, beacon, gate, sign or switch. */
		FName Id;
		/** Puzzle of a switch, block or reset button. */
		FName Puzzle;
		/** Index of a block in its puzzle. */
		int32 Block = INDEX_NONE;
		FVector2D Pos = FVector2D::ZeroVector;
		/** Half the width of a gate or half a cell of a block. */
		double HalfSize = 0.0;
		/** Ability a shrine teaches. */
		FName Ability;
	};

	/** How close the player must be. */
	CENIZALOGIC_API double InteractReach(const FInteractable& Item, const FInteractRules& Rules);

	/** False for what is spent: an open chest or gate, the taken Blade, the pieces of a solved puzzle. */
	CENIZALOGIC_API bool IsInteractableAvailable(const FInteractable& Item, const FProgress& Progress);

	/**
	 * Index of the available thing to offer, or INDEX_NONE. The one with most margin within its reach wins, so a
	 * wide gate does not hide the chest in front of it. No allocations: it can be called while walking.
	 */
	CENIZALOGIC_API int32 FindInteractable(
		TConstArrayView<FInteractable> Items, const FVector2D& Player, const FInteractRules& Rules, const FProgress& Progress);
} // namespace Ceniza
