#pragma once

#include "CoreMinimal.h"

#include "CenizaCombo.h"
#include "CenizaDataRows.h"
#include "Engine/DataTable.h"

namespace CenizaBalance
{
	/** Reads rows of DT_Balance by name and remembers which ones were missing. */
	class FRowReader
	{
	public:
		FRowReader(const UDataTable& InTable, TArray<FName>* InMissing) : Table(InTable), Missing(InMissing) {}

		double Get(const FString& Name)
		{
			const FCenizaBalanceRow* Row = Table.FindRow<FCenizaBalanceRow>(FName(*Name), TEXT("Balance"), false);
			if (!Row)
			{
				++MissingCount;
				if (Missing)
				{
					Missing->Add(FName(*Name));
				}
				return 0.0;
			}
			return Row->Value;
		}

		double Get(const TCHAR* Name) { return Get(FString(Name)); }

		int32 MissingCount = 0;

	private:
		const UDataTable& Table;
		TArray<FName>* Missing;
	};

	/** Loads DT_Balance, logging an error if it cannot be found. */
	const UDataTable* LoadBalanceTable();

	/** Reads groups Combo1..3 and Combo (CenizaBalanceCombat.cpp). */
	void ReadComboParams(FRowReader& Read, Ceniza::FComboParams& Out);

	/** Names of the rows ReadComboParams needs. */
	TConstArrayView<const TCHAR*> GetComboRowNames();

	/** Logs the rows a loader could not find. */
	void LogMissingRows(const TArray<FName>& Missing);
} // namespace CenizaBalance
