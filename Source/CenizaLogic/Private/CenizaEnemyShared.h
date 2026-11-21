#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** Tolerance when comparing a phase time built by adding many 1/60 s steps with a length. */
	inline constexpr double EnemyTimeEpsilon = 1e-9;

	/** True once Time has reached Length (within the tolerance). */
	inline bool EnemyTimeReached(double Time, double Length)
	{
		return Time + EnemyTimeEpsilon >= Length;
	}
} // namespace Ceniza
