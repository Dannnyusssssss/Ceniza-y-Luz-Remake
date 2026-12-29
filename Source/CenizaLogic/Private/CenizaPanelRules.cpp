#include "CenizaPanelRules.h"

namespace Ceniza
{
	int32 GetGridColumns(ETextSize Size)
	{
		switch (Size)
		{
			case ETextSize::Large:
				return 4;
			case ETextSize::ExtraLarge:
				return 3;
			default:
				return 5;
		}
	}

	int32 StepGrid(int32 Index, int32 Count, int32 Columns, int32 Across, int32 Down)
	{
		if (Count <= 0 || Columns <= 0)
		{
			return 0;
		}
		const int32 At = FMath::Clamp(Index, 0, Count - 1);
		const int32 Row = At / Columns;
		if (Across != 0)
		{
			const int32 Next = At + FMath::Sign(Across);
			return Next >= 0 && Next < Count && Next / Columns == Row ? Next : At;
		}
		if (Down < 0)
		{
			return Row > 0 ? At - Columns : At;
		}
		if (Down > 0)
		{
			return Row < (Count - 1) / Columns ? FMath::Min(At + Columns, Count - 1) : Count;
		}
		return At;
	}

	int32 StepGear(int32 Index, int32 Slots, int32 Items, int32 Columns, int32 Across, int32 Down)
	{
		const int32 SlotCount = FMath::Max(Slots, 0);
		const int32 Cells = FMath::Max(Items, 0);
		const int32 Out = SlotCount + Cells;
		const int32 Wide = FMath::Max(Columns, 1);
		const int32 At = FMath::Clamp(Index, 0, Out);
		if (At == Out)
		{
			// Only up leaves the way out: to the last thing over it.
			return Down < 0 && Out > 0 ? Out - 1 : At;
		}
		if (At < SlotCount)
		{
			if (Across != 0)
			{
				return FMath::Clamp(At + FMath::Sign(Across), 0, SlotCount - 1);
			}
			if (Down <= 0)
			{
				return At;
			}
			// The first column under the slot.
			const int32 Column = (At * Wide + SlotCount - 1) / SlotCount;
			return Cells > 0 ? SlotCount + FMath::Min(Column, Cells - 1) : Out;
		}
		const int32 Cell = At - SlotCount;
		if (Down < 0 && Cell < Wide)
		{
			return SlotCount > 0 ? FMath::Min((Cell % Wide) * SlotCount / Wide, SlotCount - 1) : At;
		}
		return SlotCount + StepGrid(Cell, Cells, Wide, Across, Down);
	}
} // namespace Ceniza
