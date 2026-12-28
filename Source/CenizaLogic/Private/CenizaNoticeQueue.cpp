#include "CenizaNoticeQueue.h"

namespace Ceniza
{
	void FNoticeQueue::Add(const FText& Text, double Seconds, double Now)
	{
		Entries.RemoveAll([Now](const FEntry& Entry) { return Now >= Entry.Expires; });
		const double Expires = Now + Seconds;
		for (FEntry& Entry : Entries)
		{
			if (Entry.Text.ToString() == Text.ToString())
			{
				Entry.Expires = FMath::Max(Entry.Expires, Expires);
				Entry.Said = Now;
				return;
			}
		}
		if (Entries.Num() >= Lines)
		{
			Entries.RemoveAt(0);
		}
		Entries.Add({Text, Expires, Now});
	}

	int32 FNoticeQueue::Num(double Now) const
	{
		int32 Count = 0;
		for (const FEntry& Entry : Entries)
		{
			Count += Now < Entry.Expires ? 1 : 0;
		}
		return Count;
	}

	const FText* FNoticeQueue::FindNewest(double Now) const
	{
		const FEntry* Newest = nullptr;
		for (const FEntry& Entry : Entries)
		{
			// Said at the same moment: the one added later.
			if (Now < Entry.Expires && (!Newest || Entry.Said >= Newest->Said))
			{
				Newest = &Entry;
			}
		}
		return Newest ? &Newest->Text : nullptr;
	}

	const FText* FNoticeQueue::Find(int32 Index, double Now) const
	{
		int32 Seen = 0;
		for (const FEntry& Entry : Entries)
		{
			if (Now < Entry.Expires && Seen++ == Index)
			{
				return &Entry.Text;
			}
		}
		return nullptr;
	}
} // namespace Ceniza
