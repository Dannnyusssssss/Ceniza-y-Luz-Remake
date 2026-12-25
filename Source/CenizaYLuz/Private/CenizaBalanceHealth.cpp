#include "CenizaBalance.h"

#include "CenizaBalanceReader.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaHealthData, Log, All);

namespace CenizaBalance
{
	namespace
	{
		/** Safe values: the ones in Data/Balance.csv (the player always has a few hearts and can always be hurt and recover). */
		FCenizaHealthTuning MakeSafeHealth()
		{
			FCenizaHealthTuning Safe;
			Safe.Params.StartHearts = 4;
			Safe.Params.QuartersPerHeart = 4;
			Safe.Params.MaxHearts = 20;
			Safe.Params.InvulnerableAfterHit = 1.0;
			Safe.Params.KnockbackSpeed = 700.0;
			Safe.Params.KnockbackTime = 0.22;
			Safe.Params.ReducedDamageFactor = 0.5;
			Safe.DeathScreenDelay = 1.2;
			return Safe;
		}

		bool ReadHealthRow(const UDataTable& Table, const TCHAR* Name, double& Out, TArray<FString>* OutErrors)
		{
			const FCenizaBalanceRow* Row = Table.FindRow<FCenizaBalanceRow>(FName(Name), TEXT("Health"), false);
			FString Problem;
			if (!Row)
			{
				Problem = FString::Printf(TEXT("Balance row missing: %s (a safe value is used)."), Name);
			}
			else if (!FMath::IsFinite(Row->Value) || Row->Value < Row->Min || Row->Value > Row->Max)
			{
				Problem = FString::Printf(TEXT("Balance row %s = %g is outside its range [%g, %g] (a safe value is used)."), Name,
					static_cast<double>(Row->Value), static_cast<double>(Row->Min), static_cast<double>(Row->Max));
			}
			if (!Problem.IsEmpty())
			{
				UE_LOG(LogCenizaHealthData, Error, TEXT("%s"), *Problem);
				if (OutErrors)
				{
					OutErrors->Add(Problem);
				}
				return false;
			}
			Out = Row->Value;
			return true;
		}
	} // namespace

	bool LoadHealthTuning(const UDataTable* Table, FCenizaHealthTuning& Out, TArray<FString>* OutErrors)
	{
		Out = MakeSafeHealth();
		if (!Table)
		{
			UE_LOG(LogCenizaHealthData, Error, TEXT("DT_Balance is not available: the safe health numbers are used."));
			if (OutErrors)
			{
				OutErrors->Add(TEXT("DT_Balance is not available."));
			}
			return false;
		}
		bool bGood = true;
		double Hearts = Out.Params.StartHearts;
		double Quarters = Out.Params.QuartersPerHeart;
		bGood = ReadHealthRow(*Table, TEXT("Health.StartHearts"), Hearts, OutErrors) && bGood;
		bGood = ReadHealthRow(*Table, TEXT("Health.QuartersPerHeart"), Quarters, OutErrors) && bGood;
		bGood = ReadHealthRow(*Table, TEXT("Health.InvulnerableAfterHit"), Out.Params.InvulnerableAfterHit, OutErrors) && bGood;
		bGood = ReadHealthRow(*Table, TEXT("Health.KnockbackSpeed"), Out.Params.KnockbackSpeed, OutErrors) && bGood;
		bGood = ReadHealthRow(*Table, TEXT("Health.KnockbackTime"), Out.Params.KnockbackTime, OutErrors) && bGood;
		bGood = ReadHealthRow(*Table, TEXT("Health.ReducedDamageFactor"), Out.Params.ReducedDamageFactor, OutErrors) && bGood;
		bGood = ReadHealthRow(*Table, TEXT("Health.DeathScreenDelay"), Out.DeathScreenDelay, OutErrors) && bGood;
		Out.Params.StartHearts = FMath::RoundToInt(static_cast<float>(Hearts));
		Out.Params.QuartersPerHeart = FMath::RoundToInt(static_cast<float>(Quarters));
		return bGood;
	}

	bool LoadHealthTuning(FCenizaHealthTuning& Out)
	{
		return LoadHealthTuning(LoadBalanceTable(), Out);
	}

	bool LoadLockMarkerTuning(const UDataTable* Table, FCenizaLockMarkerTuning& Out, TArray<FName>* OutMissing)
	{
		if (!Table)
		{
			return false;
		}
		FRowReader Read(*Table, OutMissing);
		Out.Height = Read.Get(TEXT("LockOn.MarkerHeight"));
		Out.BobAmplitude = Read.Get(TEXT("LockOn.MarkerBobAmplitude"));
		Out.BobSpeed = Read.Get(TEXT("LockOn.MarkerBobSpeed"));
		Out.Scale = Read.Get(TEXT("LockOn.MarkerScale"));
		Out.Strength = Read.Get(TEXT("LockOn.MarkerStrength"));
		Out.ReferenceDepth = Read.Get(TEXT("LockOn.MarkerReferenceDepth"));
		return Read.MissingCount == 0;
	}

	bool LoadLockMarkerTuning(FCenizaLockMarkerTuning& Out)
	{
		TArray<FName> Missing;
		if (!LoadLockMarkerTuning(LoadBalanceTable(), Out, &Missing))
		{
			LogMissingRows(Missing);
			return false;
		}
		return true;
	}
} // namespace CenizaBalance
