#include "CenizaBalance.h"

#include "CenizaBalanceReader.h"

namespace CenizaBalance
{
	namespace
	{
		constexpr const TCHAR* ComboRows[] = {
			TEXT("Combo1.Duration"),
			TEXT("Combo1.HitFrom"),
			TEXT("Combo1.HitTo"),
			TEXT("Combo1.ChainFrom"),
			TEXT("Combo1.Damage"),
			TEXT("Combo1.Range"),
			TEXT("Combo1.HalfArc"),
			TEXT("Combo1.Lunge"),
			TEXT("Combo2.Duration"),
			TEXT("Combo2.HitFrom"),
			TEXT("Combo2.HitTo"),
			TEXT("Combo2.ChainFrom"),
			TEXT("Combo2.Damage"),
			TEXT("Combo2.Range"),
			TEXT("Combo2.HalfArc"),
			TEXT("Combo2.Lunge"),
			TEXT("Combo3.Duration"),
			TEXT("Combo3.HitFrom"),
			TEXT("Combo3.HitTo"),
			TEXT("Combo3.ChainFrom"),
			TEXT("Combo3.Damage"),
			TEXT("Combo3.Range"),
			TEXT("Combo3.HalfArc"),
			TEXT("Combo3.Lunge"),
			TEXT("Combo.InputBuffer"),
			TEXT("Combo.Recovery"),
		};

		constexpr const TCHAR* DummyRows[] = {
			TEXT("Dummy.MaxHealth"),
			TEXT("Dummy.Radius"),
			TEXT("Dummy.ResetDelay"),
		};

		constexpr const TCHAR* FeedbackRows[] = {
			TEXT("Feedback.MaxFlashesPerSecond"),
			TEXT("Feedback.FlashDuration"),
			TEXT("Feedback.ShakeDuration"),
			TEXT("Feedback.ShakeStrength"),
			TEXT("Feedback.HitStop"),
		};
	} // namespace

	TConstArrayView<const TCHAR*> GetComboRowNames()
	{
		return MakeArrayView(ComboRows);
	}

	TConstArrayView<const TCHAR*> GetRequiredDummyRows()
	{
		return MakeArrayView(DummyRows);
	}

	TConstArrayView<const TCHAR*> GetRequiredFeedbackRows()
	{
		return MakeArrayView(FeedbackRows);
	}

	void ReadComboParams(FRowReader& Read, Ceniza::FComboParams& Out)
	{
		for (int32 Index = 0; Index < Ceniza::ComboStepCount; ++Index)
		{
			const int32 Number = Index + 1;
			Ceniza::FComboStepParams& Step = Out.Steps[Index];
			Step.Duration = Read.Get(FString::Printf(TEXT("Combo%d.Duration"), Number));
			Step.HitFrom = Read.Get(FString::Printf(TEXT("Combo%d.HitFrom"), Number));
			Step.HitTo = Read.Get(FString::Printf(TEXT("Combo%d.HitTo"), Number));
			Step.ChainFrom = Read.Get(FString::Printf(TEXT("Combo%d.ChainFrom"), Number));
			Step.Damage = Read.Get(FString::Printf(TEXT("Combo%d.Damage"), Number));
			Step.Range = Read.Get(FString::Printf(TEXT("Combo%d.Range"), Number));
			Step.HalfArc = Read.Get(FString::Printf(TEXT("Combo%d.HalfArc"), Number));
			Step.Lunge = Read.Get(FString::Printf(TEXT("Combo%d.Lunge"), Number));
		}
		Out.InputBuffer = Read.Get(TEXT("Combo.InputBuffer"));
		Out.Recovery = Read.Get(TEXT("Combo.Recovery"));
	}

	bool LoadDummyParams(const UDataTable* Table, Ceniza::FDummyParams& Out, TArray<FName>* OutMissing)
	{
		if (!Table)
		{
			return false;
		}
		FRowReader Read(*Table, OutMissing);
		Out.MaxHealth = Read.Get(TEXT("Dummy.MaxHealth"));
		Out.Radius = Read.Get(TEXT("Dummy.Radius"));
		Out.ResetDelay = Read.Get(TEXT("Dummy.ResetDelay"));
		return Read.MissingCount == 0;
	}

	bool LoadDummyParams(Ceniza::FDummyParams& Out)
	{
		const UDataTable* Table = LoadBalanceTable();
		TArray<FName> Missing;
		if (!LoadDummyParams(Table, Out, &Missing))
		{
			LogMissingRows(Missing);
			return false;
		}
		return true;
	}

	bool LoadFeedbackTuning(const UDataTable* Table, FCenizaFeedbackTuning& Out, TArray<FName>* OutMissing)
	{
		if (!Table)
		{
			return false;
		}
		FRowReader Read(*Table, OutMissing);
		Out.MaxFlashesPerSecond = FMath::RoundToInt(static_cast<float>(Read.Get(TEXT("Feedback.MaxFlashesPerSecond"))));
		Out.FlashDuration = Read.Get(TEXT("Feedback.FlashDuration"));
		Out.Shake.Duration = Read.Get(TEXT("Feedback.ShakeDuration"));
		Out.Shake.Strength = Read.Get(TEXT("Feedback.ShakeStrength"));
		Out.HitStop = Read.Get(TEXT("Feedback.HitStop"));
		return Read.MissingCount == 0;
	}

	bool LoadFeedbackTuning(FCenizaFeedbackTuning& Out)
	{
		const UDataTable* Table = LoadBalanceTable();
		TArray<FName> Missing;
		if (!LoadFeedbackTuning(Table, Out, &Missing))
		{
			LogMissingRows(Missing);
			return false;
		}
		return true;
	}
} // namespace CenizaBalance
