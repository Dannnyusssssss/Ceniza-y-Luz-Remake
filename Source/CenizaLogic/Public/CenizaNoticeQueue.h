#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/**
	 * The messages on screen while playing: a few lines at most, each for a while. A message with the same words as one still up
	 * renews it instead of standing twice, a message whose time is over takes no room, and a new one with no room left takes the
	 * place of the oldest. The clock is given by the caller.
	 */
	class CENIZALOGIC_API FNoticeQueue
	{
	public:
		/** Most messages at once. */
		static constexpr int32 Lines = 2;

		void Add(const FText& Text, double Seconds, double Now);

		/** Messages still up. */
		int32 Num(double Now) const;

		/** The words of the message at Index among those still up, the oldest first; null if there is none. */
		const FText* Find(int32 Index, double Now) const;

		/** The words of the message said last among those still up (where only one fits); null if there is none. */
		const FText* FindNewest(double Now) const;

		void Reset() { Entries.Reset(); }

	private:
		struct FEntry
		{
			FText Text;
			double Expires = 0.0;
			/** When it was last said. */
			double Said = 0.0;
		};

		TArray<FEntry, TInlineAllocator<Lines>> Entries;
	};
} // namespace Ceniza
