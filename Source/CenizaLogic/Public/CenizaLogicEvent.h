#pragma once

#include "CoreMinimal.h"

#include <type_traits>

namespace Ceniza
{
	/**
	 * Things the logic reports to the game layer (sound, effects, UI, save). The logic returns events instead of
	 * calling the engine. Add new types at the end: their numeric value must not change once data refers to it.
	 */
	enum class ELogicEventType : uint8
	{
		None = 0,
		ComboStepStarted,
		HitLanded,
		DamageTaken,
		EntityDefeated,
		DodgeStarted,
		DodgeEnded,
		PickupCollected,
		/** A screen flash is wanted. Must go through FFlashLimiter before it is shown. */
		FlashRequested,
	};

	/** Lightweight event record: plain data, no UObject, no allocation. */
	struct FLogicEvent
	{
		ELogicEventType Type = ELogicEventType::None;
		/** Logic step (FFixedStepper count) at which it happened. */
		int64 Step = 0;
		/** Who caused it and who received it; INDEX_NONE if it does not apply. Ids come from the logic, not the engine. */
		int32 SourceId = INDEX_NONE;
		int32 TargetId = INDEX_NONE;
		/** Amount that goes with the type (damage, sparks, flash intensity...). */
		float Value = 0.0f;
	};

	static_assert(std::is_trivially_copyable_v<FLogicEvent>, "FLogicEvent must stay plain data.");
} // namespace Ceniza
