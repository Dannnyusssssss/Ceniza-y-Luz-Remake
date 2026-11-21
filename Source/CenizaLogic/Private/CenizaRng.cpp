#include "CenizaRng.h"

namespace Ceniza
{
	namespace
	{
		constexpr uint64 PcgMultiplier = 6364136223846793005ULL;
		/** The 24 high bits of a draw become the mantissa of a float in [0, 1). */
		constexpr int32 FloatBits = 24;
		constexpr float FloatScale = 1.0f / static_cast<float>(1 << FloatBits);
		constexpr uint64 FullInt32Range = 1ULL << 32;
	} // namespace

	FRng::FRng(uint64 InSeed, uint64 InStream)
	{
		Seed(InSeed, InStream);
	}

	void FRng::Seed(uint64 InSeed, uint64 InStream)
	{
		State = 0;
		Increment = (InStream << 1) | 1ULL;
		NextUInt32();
		State += InSeed;
		NextUInt32();
	}

	uint32 FRng::NextUInt32()
	{
		const uint64 Old = State;
		State = Old * PcgMultiplier + Increment;
		const uint32 Xorshifted = static_cast<uint32>(((Old >> 18) ^ Old) >> 27);
		const uint32 Rotation = static_cast<uint32>(Old >> 59);
		return (Xorshifted >> Rotation) | (Xorshifted << ((0u - Rotation) & 31u));
	}

	int32 FRng::NextInt(int32 MinInclusive, int32 MaxInclusive)
	{
		if (MaxInclusive <= MinInclusive)
		{
			return MinInclusive;
		}

		const uint64 Range = static_cast<uint64>(static_cast<int64>(MaxInclusive) - MinInclusive) + 1ULL;
		if (Range == FullInt32Range)
		{
			return static_cast<int32>(static_cast<int64>(MinInclusive) + static_cast<int64>(NextUInt32()));
		}

		// Reject the low draws that would make some values more likely than others.
		const uint32 Span = static_cast<uint32>(Range);
		const uint32 Threshold = (0u - Span) % Span;
		uint32 Draw = NextUInt32();
		while (Draw < Threshold)
		{
			Draw = NextUInt32();
		}
		return static_cast<int32>(static_cast<int64>(MinInclusive) + static_cast<int64>(Draw % Span));
	}

	float FRng::NextFloat()
	{
		return static_cast<float>(NextUInt32() >> (32 - FloatBits)) * FloatScale;
	}
} // namespace Ceniza
