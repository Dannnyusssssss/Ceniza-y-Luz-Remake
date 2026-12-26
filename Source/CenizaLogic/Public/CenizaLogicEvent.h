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
		/** The player has no health left. Value = 0. */
		PlayerDefeated,
		/** The player recovered health. Value = quarters recovered. */
		PlayerHealed,
		/** The player gained a heart container. Value = hearts now. */
		HeartAdded,
		/** An enemy began the warning of its attack (SourceId = the enemy). */
		EnemyWindupStarted,
		/** The harmful part of an enemy attack began (SourceId = the enemy). */
		EnemyAttackStarted,
		/** A hit interrupted an enemy (TargetId = the enemy). */
		EnemyStaggered,
		/** An enemy fired a projectile (SourceId = the enemy). */
		ProjectileFired,
		/** A defeated enemy drops sparks (SourceId = the enemy, Value = how many). */
		SparksDropped,
		/** A wave of the arena appeared. Value = wave number (from 1). */
		WaveStarted,
		/** Every enemy of a wave is defeated. Value = wave number. */
		WaveCleared,
		/** The last wave was cleared. */
		ArenaCompleted,
		/** The target lock settled on an enemy (TargetId). */
		TargetLocked,
		/** The target lock was released or lost (TargetId = who it held). */
		TargetLost,
		/** A Pulse was fired (SourceId = the shot). */
		PulseFired,
		/** A Pulse is gone: it hit a solid or a target (TargetId) or ran out of range. */
		PulseEnded,
		/** A Dash started. Value = how far it goes, in cm. */
		DashStarted,
		DashEnded,
		/** Crystal broke. Value = how many barriers. */
		BarrierShattered,
		/** The boss (SourceId) woke up. */
		BossAwake,
		/** The warning of an attack began. Value = EGuardianAttack. */
		BossWindup,
		/** The attack began. Value = EGuardianAttack. */
		BossAttack,
		/** Change of stage. Value = the new stage. */
		BossStage,
		/** A blow stopped by its armour. */
		BossBlocked,
		BossArmorBroken,
		/** It covered itself again. */
		BossArmorBack,
		/** It faded away: the progress takes note and its gates open. */
		BossDefeated,
		/** It went back to sleep because the player left the room. */
		BossReset,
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
