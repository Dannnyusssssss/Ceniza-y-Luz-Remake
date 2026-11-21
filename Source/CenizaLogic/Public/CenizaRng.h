#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/**
	 * Seeded random generator: PCG32 (XSH-RR variant, 64-bit state), by M. E. O'Neill (pcg-random.org).
	 *
	 *   state = state * 6364136223846793005 + inc          (inc is odd and picks the stream)
	 *   output = rotr32((uint32)(((old >> 18) ^ old) >> 27), old >> 59)
	 *
	 * The same seed and stream always give the same sequence on every platform. All game randomness goes
	 * through an instance of this class that the caller injects; never use global random functions in the logic.
	 */
	class CENIZALOGIC_API FRng
	{
	public:
		static constexpr uint64 DefaultSeed = 0x853c49e6748fea9bULL;
		static constexpr uint64 DefaultStream = 0xda3e39cb94b95bdbULL;

		explicit FRng(uint64 InSeed = DefaultSeed, uint64 InStream = DefaultStream);

		/** Restarts the sequence from the given seed and stream. */
		void Seed(uint64 InSeed, uint64 InStream = DefaultStream);

		/** Next 32 uniform random bits. */
		uint32 NextUInt32();

		/** Uniform integer in [MinInclusive, MaxInclusive], without modulo bias. Returns MinInclusive if Max < Min. */
		int32 NextInt(int32 MinInclusive, int32 MaxInclusive);

		/** Uniform float in [0, 1): 24 random bits, so 1.0 is never returned. */
		float NextFloat();

	private:
		uint64 State = 0;
		uint64 Increment = 0;
	};
} // namespace Ceniza
