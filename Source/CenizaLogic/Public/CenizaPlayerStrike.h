#pragma once

#include "CoreMinimal.h"

#include "CenizaCombo.h"
#include "CenizaEnemy.h"
#include "CenizaHit.h"
#include "CenizaLogicEvent.h"
#include "CenizaRng.h"

namespace Ceniza
{
	/** One blow of the player's blade, as it reaches the targets: the strike zone of IsInStrikeZone plus damage and swing id. */
	struct FStrikeSpec
	{
		FVector2D AttackerPos = FVector2D::ZeroVector;
		double FacingYaw = 0.0;
		/** Reach from the attacker's centre in cm and half the angle of the cone in front, in radians. */
		double Range = 0.0;
		double HalfArc = 0.0;
		/** Damage of the swing (the same for every target in the zone). */
		double Damage = 0.0;
		/** FCombo::GetSwingId(): a target takes at most one blow from each swing. */
		int32 SwingId = 0;
	};

	/** The blow that the current swing of the combo can land from Position, facing Yaw. */
	CENIZALOGIC_API FStrikeSpec MakeStrikeSpec(const FComboStepParams& Step, const FVector2D& Position, double Yaw, int32 SwingId);

	/**
	 * Hits every enemy that can be hit and is inside the strike zone. Each one takes the damage once per swing (FEnemy::ReceiveHit
	 * keeps the swing id), so calling it on every step of the open hit window is safe. Returns how many enemies were hurt.
	 * Reports what ReceiveHit reports. The caller asks for one hit stop and one shake if the result is above zero.
	 */
	CENIZALOGIC_API int32 ApplyStrike(
		const FStrikeSpec& Strike, TArrayView<FEnemy> Enemies, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events);

	/** Same for enemies that live apart (one actor each): the list holds pointers to them. Null entries are skipped. */
	CENIZALOGIC_API int32 ApplyStrike(
		const FStrikeSpec& Strike, TConstArrayView<FEnemy*> Enemies, FRng& Rng, int64 StepIndex, TArray<FLogicEvent>& Events);
} // namespace Ceniza
