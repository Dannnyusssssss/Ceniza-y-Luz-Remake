#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/**
	 * Tells one attack of one foe apart from every other (a volley of shards is one attack), so that dodging it is rewarded
	 * only once. 0 is no attack: serials start at 1.
	 */
	inline uint64 MakeAttackKey(int32 SourceId, uint32 Serial)
	{
		return Serial == 0 ? 0 : (static_cast<uint64>(static_cast<uint32>(SourceId)) << 32) | Serial;
	}

	/** Who attacks in an attack key. */
	inline int32 AttackSource(uint64 Key)
	{
		return static_cast<int32>(static_cast<uint32>(Key >> 32));
	}
} // namespace Ceniza
