#include "CenizaUiContext.h"

#include "CenizaMenu.h"
#include "CenizaTextSubsystem.h"
#include "HAL/FileManager.h"

using namespace Ceniza;

FText FCenizaUiContext::T(const TCHAR* Key) const
{
	return Texts ? Texts->Get(FName(Key)) : FText::FromString(Key);
}

FText FCenizaUiContext::Keys(const TCHAR* Key) const
{
	return Texts ? Texts->GetWithKeys(FName(Key)) : FText::FromString(Key);
}

FText FCenizaUiContext::Number(int64 Value) const
{
	return Texts ? Texts->Number(Value) : FText::GetEmpty();
}

FText FCenizaUiContext::SaveDate(const FString& SavePath) const
{
	const FDateTime Utc = IFileManager::Get().GetTimeStamp(*SavePath);
	const FDateTime Now = FDateTime::Now();
	// The file system answers in universal time; the player reads the clock on the wall.
	const FTimespan Offset = FTimespan::FromMinutes(FMath::RoundToDouble((Now - FDateTime::UtcNow()).GetTotalMinutes()));
	// A file that cannot be asked gives the first date there is: nothing can be taken from it.
	const bool bKnown = Utc > FDateTime::MinValue() + FTimespan::FromDays(1);
	const FSaveDate Date = DescribeSaveDate(bKnown ? Utc + Offset : Utc, Now);
	if (Date.Day == ESaveDay::Hidden)
	{
		return FText::GetEmpty();
	}

	FText When;
	if (Date.Day == ESaveDay::Other)
	{
		const FString MonthKey = FString::Printf(TEXT("Date.Month.%02d"), Date.Month);
		When = FText::Format(T(TEXT("Date.DayMonth")), Number(Date.DayOfMonth), T(*MonthKey));
		if (!Date.bThisYear)
		{
			When = FText::Format(T(TEXT("Date.DayMonth")), When, Number(Date.Year));
		}
	}
	else
	{
		const FText Time = FText::FromString(FString::Printf(TEXT("%d:%02d"), Date.Hour, Date.Minute));
		When = FText::Format(T(Date.Day == ESaveDay::Today ? TEXT("Date.Today") : TEXT("Date.Yesterday")), Time);
	}
	return FText::Format(T(TEXT("Menu.Save.Date")), When);
}
