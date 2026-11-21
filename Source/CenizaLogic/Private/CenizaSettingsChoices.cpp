#include "CenizaSettingsChoices.h"

namespace Ceniza
{
	namespace
	{
		bool IsValidFpsLimit(int32 Limit)
		{
			return Limit == 0 || (Limit >= SettingsLimits::FpsLimitMinActive && SettingsLimits::FpsLimit.Contains(Limit));
		}

		bool IsValidResolution(FIntPoint Size)
		{
			return SettingsLimits::ResolutionWidth.Contains(Size.X) && SettingsLimits::ResolutionHeight.Contains(Size.Y);
		}

		/** Smaller resolutions first; same area: the narrower one. */
		bool ResolutionLess(const FIntPoint& A, const FIntPoint& B)
		{
			const int64 AreaA = static_cast<int64>(A.X) * A.Y;
			const int64 AreaB = static_cast<int64>(B.X) * B.Y;
			return AreaA != AreaB ? AreaA < AreaB : A.X < B.X;
		}
	} // namespace

	double GetTextScale(ETextSize Size)
	{
		switch (Size)
		{
			case ETextSize::Large:
				return TextScaleLarge;
			case ETextSize::ExtraLarge:
				return TextScaleExtraLarge;
			default:
				return TextScaleNormal;
		}
	}

	TArray<int32> MakeFpsLimitChoices(int32 Current)
	{
		TArray<int32> Choices;
		for (const int32 Preset : FpsLimitPresets)
		{
			Choices.Add(Preset);
		}
		if (IsValidFpsLimit(Current) && !Choices.Contains(Current))
		{
			// Keep the list ordered: caps ascending, "no cap" last.
			int32 Place = 0;
			while (Place < Choices.Num() && Choices[Place] != 0 && Choices[Place] < Current)
			{
				++Place;
			}
			Choices.Insert(Current, Place);
		}
		return Choices;
	}

	TArray<FIntPoint> MakeResolutionChoices(TConstArrayView<FIntPoint> Available, FIntPoint Current)
	{
		TArray<FIntPoint> Choices;
		for (const FIntPoint& Size : Available)
		{
			if (IsValidResolution(Size))
			{
				Choices.AddUnique(Size);
			}
		}
		if (IsValidResolution(Current))
		{
			Choices.AddUnique(Current);
		}
		Choices.Sort(ResolutionLess);
		return Choices;
	}

	TArray<float> MakeStepValues(float Min, float Max, float Step)
	{
		TArray<float> Values;
		if (!FMath::IsFinite(Min) || !FMath::IsFinite(Max) || Max < Min)
		{
			return Values;
		}
		Values.Add(Min);
		if (Step > 0.0f && FMath::IsFinite(Step))
		{
			// Count the steps as whole numbers so the values do not drift by adding.
			const int32 Count = FMath::FloorToInt((Max - Min) / Step + 1e-4f);
			for (int32 Index = 1; Index <= Count; ++Index)
			{
				Values.Add(Min + Step * static_cast<float>(Index));
			}
		}
		if (Values.Last() < Max - 1e-4f)
		{
			Values.Add(Max);
		}
		else
		{
			Values.Last() = FMath::Min(Values.Last(), Max);
		}
		return Values;
	}

	int32 FindNearestIndex(TConstArrayView<float> Values, float Target)
	{
		int32 Best = INDEX_NONE;
		float BestDistance = 0.0f;
		for (int32 Index = 0; Index < Values.Num(); ++Index)
		{
			const float Distance = FMath::Abs(Values[Index] - Target);
			if (Best == INDEX_NONE || Distance < BestDistance)
			{
				Best = Index;
				BestDistance = Distance;
			}
		}
		return Best;
	}

	int32 StepIndex(int32 Index, int32 Count, int32 Delta, bool bWrap)
	{
		if (Count <= 0)
		{
			return 0;
		}
		const int32 Moved = Index + Delta;
		if (bWrap)
		{
			return ((Moved % Count) + Count) % Count;
		}
		return FMath::Clamp(Moved, 0, Count - 1);
	}

	bool NeedsDisplayApply(const FSettings& Before, const FSettings& After)
	{
		return Before.Quality != After.Quality || Before.ResolutionWidth != After.ResolutionWidth ||
			   Before.ResolutionHeight != After.ResolutionHeight || Before.WindowMode != After.WindowMode ||
			   Before.bVSync != After.bVSync || Before.FpsLimit != After.FpsLimit;
	}
} // namespace Ceniza
