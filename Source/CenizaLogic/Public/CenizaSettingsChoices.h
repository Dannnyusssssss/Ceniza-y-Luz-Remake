#pragma once

#include "CoreMinimal.h"

#include "CenizaSettings.h"

namespace Ceniza
{
	/** Factor the whole interface is scaled by for each text size (Normal, Large, Extra large). */
	inline constexpr double TextScaleNormal = 1.0;
	inline constexpr double TextScaleLarge = 1.25;
	inline constexpr double TextScaleExtraLarge = 1.5;

	/** Frame-rate caps offered in the menu, besides the current one (0 = no cap). */
	inline constexpr int32 FpsLimitPresets[] = {30, 60, 90, 120, 144, 0};

	/** Step of the camera sensitivity choices, of the field of view (degrees) and of the volumes. */
	inline constexpr float SensitivityStep = 0.1f;
	inline constexpr float FieldOfViewStep = 5.0f;
	inline constexpr float VolumeStep = 0.1f;

	CENIZALOGIC_API double GetTextScale(ETextSize Size);

	/** Caps to offer (the presets, in order); Current is added in its place if it is a valid cap that is not a preset. */
	CENIZALOGIC_API TArray<int32> MakeFpsLimitChoices(int32 Current);

	/**
	 * Resolutions to offer: the ones the screen reports that fit the allowed range, without repeats, smallest first. Current is
	 * added if it is valid and not in the list.
	 */
	CENIZALOGIC_API TArray<FIntPoint> MakeResolutionChoices(TConstArrayView<FIntPoint> Available, FIntPoint Current);

	/** Values from Min to Max (inclusive) in steps of Step, with Max always last. A non-positive step gives only Min and Max. */
	CENIZALOGIC_API TArray<float> MakeStepValues(float Min, float Max, float Step);

	/** Index of the value closest to Target (INDEX_NONE if the list is empty). */
	CENIZALOGIC_API int32 FindNearestIndex(TConstArrayView<float> Values, float Target);

	/** Moves Index by Delta inside [0, Count): wrapping around, or stopping at the ends. Count <= 0 gives 0. */
	CENIZALOGIC_API int32 StepIndex(int32 Index, int32 Count, int32 Delta, bool bWrap);

	/** True if a change from Before to After needs the graphics, window or frame-rate settings applied to the engine again. */
	CENIZALOGIC_API bool NeedsDisplayApply(const FSettings& Before, const FSettings& After);
} // namespace Ceniza
