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
} // namespace Ceniza
