#pragma once

#include "CoreMinimal.h"

/* The geometry and focus rules of the interface: its scale, where menus sit on wide screens and where the focus goes. */
namespace Ceniza
{
	/** The interface is designed on a short side of 1080. */
	inline constexpr float UiDesignShortSide = 1080.0f;
	/** Below this scale the smallest text would drop under 18 real pixels: what does not fit scrolls. */
	inline constexpr float UiMinScale = 0.91f;
	/** Menus are centred in an area of this shape on wider screens. */
	inline constexpr float UiMenuAspect = 16.0f / 9.0f;

	/** Screen pixels per design pixel: the short side over 1080, never under UiMinScale. */
	CENIZALOGIC_API float GetUiScale(int32 Width, int32 Height);

	/** Width of the centred menu area on a screen (or widget) of this size. */
	CENIZALOGIC_API float GetMenuWidth(float Width, float Height);

	/**
	 * The item Step places from Current (+1 or -1) among Count, skipping the unusable ones. A vertical list wraps around; a
	 * row or a grid does not. Current if there is nowhere to go.
	 */
	CENIZALOGIC_API int32 StepFocus(int32 Current, int32 Step, int32 Count, bool bWrap, TFunctionRef<bool(int32)> IsUsable);

	/**
	 * Where the focus goes when the item at Index is gone or cannot hold it: Index itself if usable, else the closest one (the
	 * one after before the one before). INDEX_NONE if no item is usable.
	 */
	CENIZALOGIC_API int32 NearestFocus(int32 Index, int32 Count, TFunctionRef<bool(int32)> IsUsable);
} // namespace Ceniza
