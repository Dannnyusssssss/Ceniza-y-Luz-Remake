#include "CenizaMenu.h"

#include "CenizaWorld.h"

namespace Ceniza
{
	FSaveSummary SummarizeSave(
		bool bFileExisted, const FSaveParseResult& Parse, const FGameCatalog& Catalog, TFunctionRef<bool(FName)> HasMap)
	{
		FSaveSummary Summary;
		if (!bFileExisted)
		{
			return Summary;
		}
		if (Parse.bWasCorrupt)
		{
			Summary.State = ESaveState::Unreadable;
			return Summary;
		}
		FProgress Progress = Parse.Progress;
		LeaveMissingZone(Progress, Catalog, HasMap);
		Summary.State = ESaveState::Ready;
		Summary.Character = Progress.Character;
		Summary.Zone = Progress.Place.Zone;
		Summary.Hearts = MaxHearts(Progress, Catalog);
		Summary.Sparks = GetSparks(Progress, Catalog);
		return Summary;
	}

	FSaveDate DescribeSaveDate(const FDateTime& Saved, const FDateTime& Now)
	{
		FSaveDate Date;
		// Compared as instants first: an absurd date is not even turned into a calendar day.
		if (Saved < FDateTime(OldestSaveYear, 1, 1) || Saved > Now + FTimespan::FromDays(SaveDateSlackDays))
		{
			return Date;
		}
		Date.Year = Saved.GetYear();
		Date.Month = Saved.GetMonth();
		Date.DayOfMonth = Saved.GetDay();
		Date.Hour = Saved.GetHour();
		Date.Minute = Saved.GetMinute();
		Date.bThisYear = Saved.GetYear() == Now.GetYear();
		const int32 DaysAgo = static_cast<int32>((Now.GetDate() - Saved.GetDate()).GetTotalDays());
		Date.Day = DaysAgo == 0 ? ESaveDay::Today : (DaysAgo == 1 ? ESaveDay::Yesterday : ESaveDay::Other);
		return Date;
	}

	double GetMenuDrift(double Seconds)
	{
		return MenuDriftDegrees * FMath::Sin(UE_DOUBLE_TWO_PI * Seconds / MenuDriftPeriodSeconds);
	}

	int32 GetMenuFrameLimit(int32 PlayerLimit)
	{
		return PlayerLimit > 0 ? FMath::Min(PlayerLimit, MenuFrameRate) : MenuFrameRate;
	}
} // namespace Ceniza
