#pragma once

#include "CoreMinimal.h"

#include "CenizaSettings.h"

/* The rules of the panels of the adventure (shop and inventory): no accidental second press, and where the focus goes in a grid. */
namespace Ceniza
{
	/** Seconds after a question opens, or after a deal, in which Confirm is not taken. */
	inline constexpr double UiConfirmDelay = 0.25;

	/** Seconds after the defeat screen comes up in which Confirm is not taken: an attack pressed while falling is not a choice. */
	inline constexpr double UiDeathConfirmDelay = 0.4;

	/** What Confirm does on the item with the focus: the action bar says it. */
	enum class EConfirmHint : uint8
	{
		/** Confirm does nothing there: no hint. */
		None,
		Confirm,
		Buy,
		Sell,
		Drink,
		Equip,
		Unequip,
		Replace,
	};

	/** What Confirm does with a talisman, on its cell of the grid or on the slot that holds it. */
	enum class EGearAction : uint8
	{
		None,
		Equip,
		Unequip,
		/** Every slot is taken: the player is asked which one it takes the place of. */
		ChooseSlot,
	};

	/** A talisman of the grid. */
	inline EGearAction GetTalismanAction(bool bEquipped, int32 EquippedCount, int32 Slots)
	{
		if (bEquipped)
		{
			return EGearAction::Unequip;
		}
		if (Slots <= 0)
		{
			return EGearAction::None;
		}
		return EquippedCount < Slots ? EGearAction::Equip : EGearAction::ChooseSlot;
	}

	/** A slot: what it holds is taken off. The worn ones fill the slots in order. */
	inline EGearAction GetSlotAction(int32 Slot, int32 EquippedCount)
	{
		return Slot >= 0 && Slot < EquippedCount ? EGearAction::Unequip : EGearAction::None;
	}

	inline EConfirmHint GetGearConfirmHint(EGearAction Action)
	{
		switch (Action)
		{
			case EGearAction::Equip:
				return EConfirmHint::Equip;
			case EGearAction::Unequip:
				return EConfirmHint::Unequip;
			case EGearAction::ChooseSlot:
				return EConfirmHint::Replace;
			default:
				return EConfirmHint::None;
		}
	}

	/**
	 * The shop: Focus is the row (OfferCount and past it are the rows that leave). bCanDeal: the offer can be bought or
	 * sold right now.
	 */
	inline EConfirmHint GetShopConfirmHint(int32 Focus, int32 OfferCount, bool bSelling, bool bCanDeal)
	{
		if (Focus < 0 || Focus >= OfferCount)
		{
			return EConfirmHint::Confirm;
		}
		if (!bCanDeal)
		{
			return EConfirmHint::None;
		}
		return bSelling ? EConfirmHint::Sell : EConfirmHint::Buy;
	}

	/** The inventory: Focus is the cell (CellCount and past it are the rows that leave). bCanDrink: it can be drunk now. */
	inline EConfirmHint GetBagConfirmHint(int32 Focus, int32 CellCount, bool bCanDrink)
	{
		if (Focus < 0 || Focus >= CellCount)
		{
			return EConfirmHint::Confirm;
		}
		return bCanDrink ? EConfirmHint::Drink : EConfirmHint::None;
	}

	/** Keeps a quick second press from buying, selling or drinking again. The clock is given by the caller. */
	class FConfirmGuard
	{
	public:
		/** A question opened or something was done: the next presses have to wait. */
		void Arm(double Now, double Delay = UiConfirmDelay) { ReadyAt = Now + Delay; }

		bool IsReady(double Now) const { return Now >= ReadyAt; }

		/** True if this press counts; it counts once, and the next one waits again. */
		bool TryAccept(double Now)
		{
			if (!IsReady(Now))
			{
				return false;
			}
			Arm(Now);
			return true;
		}

	private:
		double ReadyAt = 0.0;
	};

	/** Columns of the inventory's grid: 5, 4 or 3 as the text grows. */
	CENIZALOGIC_API int32 GetGridColumns(ETextSize Size);

	/**
	 * A move in a grid of Count cells, one step across or down (-1 or +1, the other 0). It never wraps: at an edge it stays.
	 * Down from a row over a shorter last one goes to the last cell; down from the last row returns Count (out of the grid).
	 */
	CENIZALOGIC_API int32 StepGrid(int32 Index, int32 Count, int32 Columns, int32 Across, int32 Down);

	/**
	 * The same move in a tab with a row of Slots over its grid of Items. Index: 0 to Slots - 1 are the slots, then the cells
	 * of the grid, and Slots + Items is the way out under it. Going up from the grid and down from the slots keeps to the
	 * same side. With no slots it is the grid and its way out.
	 */
	CENIZALOGIC_API int32 StepGear(int32 Index, int32 Slots, int32 Items, int32 Columns, int32 Across, int32 Down);
} // namespace Ceniza
