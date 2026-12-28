#include "CenizaUiLayout.h"

namespace Ceniza
{
	float GetUiScale(int32 Width, int32 Height)
	{
		const float ShortSide = static_cast<float>(FMath::Min(Width, Height));
		return FMath::Max(ShortSide / UiDesignShortSide, UiMinScale);
	}

	float GetMenuWidth(float Width, float Height)
	{
		return FMath::Min(Width, Height * UiMenuAspect);
	}

	int32 StepFocus(int32 Current, int32 Step, int32 Count, bool bWrap, TFunctionRef<bool(int32)> IsUsable)
	{
		if (Count <= 0 || Step == 0)
		{
			return Current;
		}
		const int32 Direction = Step > 0 ? 1 : -1;
		int32 Index = Current;
		for (int32 Tried = 0; Tried < Count; ++Tried)
		{
			Index += Direction;
			if (Index < 0 || Index >= Count)
			{
				if (!bWrap)
				{
					return Current;
				}
				Index = Direction > 0 ? 0 : Count - 1;
			}
			if (IsUsable(Index))
			{
				return Index;
			}
		}
		return Current;
	}

	int32 NearestFocus(int32 Index, int32 Count, TFunctionRef<bool(int32)> IsUsable)
	{
		if (Count <= 0)
		{
			return INDEX_NONE;
		}
		const int32 Start = FMath::Clamp(Index, 0, Count - 1);
		for (int32 Distance = 0; Distance < Count; ++Distance)
		{
			const int32 After = Start + Distance;
			if (After < Count && IsUsable(After))
			{
				return After;
			}
			const int32 Before = Start - Distance;
			if (Distance > 0 && Before >= 0 && IsUsable(Before))
			{
				return Before;
			}
		}
		return INDEX_NONE;
	}
} // namespace Ceniza
