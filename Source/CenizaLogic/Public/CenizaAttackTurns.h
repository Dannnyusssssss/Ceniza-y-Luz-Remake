#pragma once

#include "CoreMinimal.h"

#include "CenizaEnemy.h"
#include "CenizaRng.h"

namespace Ceniza
{
	/**
	 * Shares out the attack turns of one step, before the enemies take it. An enemy attacking keeps its turn; the free ones go to
	 * those that want one, longest without attacking first (the Rng settles ties), never past MaxAttackers nor MaxHeavyAttackers.
	 *
	 * Nothing is stored here: a turn is freed by the attack ending, the enemy falling, being staggered, losing interest or simply
	 * no longer being in the list (removed, zone left), so none can be lost. Null entries are skipped. No allocation up to 32.
	 */
	CENIZALOGIC_API void AssignAttackTurns(
		TConstArrayView<FEnemy*> Enemies, const FEnemyContext& Context, const FEnemyTactics& Tactics, FRng& Rng);
} // namespace Ceniza
