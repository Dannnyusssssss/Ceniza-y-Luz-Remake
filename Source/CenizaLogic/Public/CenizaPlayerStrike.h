#pragma once

#include "CoreMinimal.h"

#include "CenizaCombo.h"
#include "CenizaEnemy.h"
#include "CenizaHit.h"
#include "CenizaLogicEvent.h"
#include "CenizaProjectile.h"
#include "CenizaRng.h"
#include "Templates/Function.h"

namespace Ceniza
{
	/**
	 * Asked of the world: true if something solid (a wall, a pillar, a trunk, a closed gate) stands between the attacker and the
	 * point To of the ground plane, at the height of the blade.
	 */
	using FIsStrikeBlocked = TFunctionRef<bool(const FVector2D& To)>;

	/** How far to each side of its centre (share of its radius) a target is looked at: a little inside its outline. */
	inline constexpr double StrikeSideShare = 0.9;

	/**
	 * A blow reaches a target unless its centre and both of its sides are covered, so that grazing a corner does not waste the
	 * blow. The sides are asked only when the centre is covered.
	 */
	CENIZALOGIC_API bool IsStrikeLineClear(
		const FVector2D& AttackerPos, const FVector2D& TargetPos, double TargetRadius, FIsStrikeBlocked IsBlocked);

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
		/** The counter-attack of a perfect dodge: it staggers anyone it hurts. */
		bool bCounter = false;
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

	/**
	 * The same in a world with obstacles: an enemy without a clear line (IsStrikeLineClear) is not hurt, and keeps its one blow
	 * of this swing, so it can still take it if it comes into view while the hit window is open. Only enemies the blow would
	 * otherwise hurt are asked about.
	 */
	CENIZALOGIC_API int32 ApplyStrike(const FStrikeSpec& Strike, TConstArrayView<FEnemy*> Enemies, FRng& Rng, int64 StepIndex,
		TArray<FLogicEvent>& Events, FIsStrikeBlocked IsBlocked);

	/**
	 * The blade cuts the projectiles of Field inside the strike zone that nothing covers: they are removed and their ids
	 * appended to OutCut. Returns how many.
	 */
	CENIZALOGIC_API int32 CutProjectiles(const FStrikeSpec& Strike, FProjectileField& Field,
		TArray<int32, TInlineAllocator<MaxLiveProjectiles>>& OutCut, FIsStrikeBlocked IsBlocked);
} // namespace Ceniza
