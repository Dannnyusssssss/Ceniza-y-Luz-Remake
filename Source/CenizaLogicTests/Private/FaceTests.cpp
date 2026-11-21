#include "CenizaFace.h"
#include "CenizaFixedStep.h"
#include "CenizaRng.h"
#include "CenizaTestFlags.h"
#include "CenizaTestParams.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr uint64 FaceTestSeed = 20240607ULL;

	/** One closed-eyes period: when it started and how long it lasted, in seconds. */
	struct FFaceBlink
	{
		double Start = 0.0;
		double Length = 0.0;
	};

	/** Runs Seconds of calm (no blow, no hit) and returns the blinks seen. */
	TArray<FFaceBlink> FaceTestCalm(uint64 Seed, double Seconds, const Ceniza::FFaceParams& Params)
	{
		Ceniza::FRng Rng(Seed);
		Ceniza::FFace Face;
		TArray<FFaceBlink> Blinks;
		const int32 Steps = FMath::RoundToInt(Seconds * Ceniza::FixedStepHz);
		bool bClosed = false;
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			const Ceniza::EFaceExpression Expression = Face.Step(Ceniza::FFaceInput(), Params, Rng);
			const double Now = Step * Ceniza::FixedStepSeconds;
			if (Expression == Ceniza::EFaceExpression::Blink)
			{
				if (!bClosed)
				{
					Blinks.Add({Now, 0.0});
				}
				Blinks.Last().Length += Ceniza::FixedStepSeconds;
			}
			bClosed = Expression == Ceniza::EFaceExpression::Blink;
		}
		return Blinks;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFaceIndicesTest, "CenizaYLuz.Logic.Face.ExpressionIndices", CENIZA_LOGIC_TEST_FLAGS)
bool FFaceIndicesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Neutral is 0"), static_cast<int32>(Ceniza::EFaceExpression::Neutral), 0);
	TestEqual(TEXT("Blink is 1"), static_cast<int32>(Ceniza::EFaceExpression::Blink), 1);
	TestEqual(TEXT("Effort is 2"), static_cast<int32>(Ceniza::EFaceExpression::Effort), 2);

	Ceniza::FRng Rng(FaceTestSeed);
	Ceniza::FFace Face;
	TestTrue(TEXT("It starts neutral"), Face.Step(Ceniza::FFaceInput(), CenizaTest::FaceParams(), Rng) == Ceniza::EFaceExpression::Neutral);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFaceBlinkTest, "CenizaYLuz.Logic.Face.BlinkIntervalsAndDuration", CENIZA_LOGIC_TEST_FLAGS)
bool FFaceBlinkTest::RunTest(const FString& Parameters)
{
	const Ceniza::FFaceParams Params = CenizaTest::FaceParams();
	const TArray<FFaceBlink> Blinks = FaceTestCalm(FaceTestSeed, 600.0, Params);
	if (!TestTrue(TEXT("It blinks now and then"), Blinks.Num() > 80))
	{
		return false;
	}
	TestTrue(TEXT("The first blink comes inside the interval"), Blinks[0].Start >= Params.BlinkIntervalMin - Ceniza::FixedStepSeconds &&
																	Blinks[0].Start <= Params.BlinkIntervalMax + Ceniza::FixedStepSeconds);

	bool bLengthsRight = true;
	bool bGapsInRange = true;
	double ShortestGap = 1e9;
	double LongestGap = 0.0;
	for (int32 Index = 0; Index < Blinks.Num(); ++Index)
	{
		// The eyes stay closed BlinkDuration, to within one step.
		bLengthsRight = bLengthsRight && FMath::Abs(Blinks[Index].Length - Params.BlinkDuration) <= Ceniza::FixedStepSeconds + 1e-9;
		if (Index > 0)
		{
			// Time with the eyes open between two blinks.
			const double Gap = Blinks[Index].Start - (Blinks[Index - 1].Start + Blinks[Index - 1].Length);
			ShortestGap = FMath::Min(ShortestGap, Gap);
			LongestGap = FMath::Max(LongestGap, Gap);
			bGapsInRange = bGapsInRange && Gap >= Params.BlinkIntervalMin - Ceniza::FixedStepSeconds - 1e-9 &&
						   Gap <= Params.BlinkIntervalMax + Ceniza::FixedStepSeconds + 1e-9;
		}
	}
	TestTrue(TEXT("Every blink lasts Face.BlinkDuration"), bLengthsRight);
	TestTrue(TEXT("Every wait is between Face.BlinkIntervalMin and Face.BlinkIntervalMax"), bGapsInRange);
	TestTrue(TEXT("The waits are not all the same: the interval is random"), LongestGap - ShortestGap > 1.0);

	// More than 3 blinks in any second would be too many; the data keeps it under 2.
	bool bUnderLimit = true;
	for (int32 Index = 0; Index + 3 < Blinks.Num(); ++Index)
	{
		bUnderLimit = bUnderLimit && Blinks[Index + 3].Start - Blinks[Index].Start > 1.0;
	}
	TestTrue(TEXT("Never 4 blinks inside one second"), bUnderLimit);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFaceSeedTest, "CenizaYLuz.Logic.Face.BlinkIsDeterministic", CENIZA_LOGIC_TEST_FLAGS)
bool FFaceSeedTest::RunTest(const FString& Parameters)
{
	const Ceniza::FFaceParams Params = CenizaTest::FaceParams();
	const TArray<FFaceBlink> A = FaceTestCalm(FaceTestSeed, 120.0, Params);
	const TArray<FFaceBlink> B = FaceTestCalm(FaceTestSeed, 120.0, Params);
	const TArray<FFaceBlink> Other = FaceTestCalm(FaceTestSeed + 1, 120.0, Params);
	bool bSame = A.Num() == B.Num() && A.Num() > 0;
	for (int32 Index = 0; Index < A.Num() && bSame; ++Index)
	{
		bSame = A[Index].Start == B[Index].Start && A[Index].Length == B[Index].Length;
	}
	TestTrue(TEXT("The same seed gives the same blinks"), bSame);
	bool bDifferent = A.Num() != Other.Num();
	for (int32 Index = 0; Index < A.Num() && Index < Other.Num() && !bDifferent; ++Index)
	{
		bDifferent = A[Index].Start != Other[Index].Start;
	}
	TestTrue(TEXT("Another seed gives other blinks"), bDifferent);

	// A fixed seed gives a known first blink: this guards the draw (one random number per wait).
	Ceniza::FRng Check(FaceTestSeed);
	const double FirstWait =
		Params.BlinkIntervalMin + (Params.BlinkIntervalMax - Params.BlinkIntervalMin) * static_cast<double>(Check.NextFloat());
	TestTrue(TEXT("The first blink starts when the first draw says, to within a step"),
		A.Num() > 0 && FMath::Abs(A[0].Start - FirstWait) <= Ceniza::FixedStepSeconds + 1e-9);

	// The shortest and longest waits can be asked for, and a swapped or negative range never breaks.
	Ceniza::FFaceParams Swapped = Params;
	Swapped.BlinkIntervalMin = 5.0;
	Swapped.BlinkIntervalMax = 1.0;
	const TArray<FFaceBlink> Odd = FaceTestCalm(FaceTestSeed, 60.0, Swapped);
	TestTrue(
		TEXT("A swapped range blinks at the larger of the two"), Odd.Num() > 0 && Odd[0].Start >= 5.0 - 2.0 * Ceniza::FixedStepSeconds);
	Ceniza::FFaceParams None = Params;
	None.BlinkDuration = 0.0;
	TestEqual(TEXT("A blink of no length never shows"), FaceTestCalm(FaceTestSeed, 60.0, None).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFaceEffortTest, "CenizaYLuz.Logic.Face.Effort", CENIZA_LOGIC_TEST_FLAGS)
bool FFaceEffortTest::RunTest(const FString& Parameters)
{
	using Ceniza::EFaceExpression;
	const Ceniza::FFaceParams Params = CenizaTest::FaceParams();
	const double Dt = Ceniza::FixedStepSeconds;
	Ceniza::FRng Rng(FaceTestSeed);
	Ceniza::FFace Face;
	for (int32 Step = 0; Step < 30; ++Step)
	{
		Face.Step(Ceniza::FFaceInput(), Params, Rng);
	}
	TestTrue(TEXT("Calm before the blow"), Face.GetExpression() == EFaceExpression::Neutral);

	// The blade can hurt for 7 steps: the face strains from the first one and keeps it EffortHold after the last.
	Ceniza::FFaceInput Swing;
	Swing.bHitWindowOpen = true;
	for (int32 Step = 0; Step < 7; ++Step)
	{
		TestTrue(TEXT("Effort while the blade can hurt"), Face.Step(Swing, Params, Rng) == EFaceExpression::Effort);
	}
	const int32 HoldSteps = FMath::CeilToInt(Params.EffortHold / Dt - 1e-9);
	int32 Held = 0;
	while (Held < 60 && Face.Step(Ceniza::FFaceInput(), Params, Rng) == EFaceExpression::Effort)
	{
		++Held;
	}
	// Step Held + 1 is the first one without effort: the hold lasts EffortHold, to within one step.
	TestTrue(TEXT("The effort face is held for Face.EffortHold after the blow"), FMath::Abs(Held * Dt - Params.EffortHold) <= Dt + 1e-9);
	TestTrue(TEXT("Hold length in steps"), Held >= HoldSteps - 1 && Held <= HoldSteps);

	// A hit taken does the same.
	Ceniza::FFaceInput Hurt;
	Hurt.bHurt = true;
	TestTrue(TEXT("Effort when hurt"), Face.Step(Hurt, Params, Rng) == EFaceExpression::Effort);
	TestTrue(TEXT("And held after it"), Face.Step(Ceniza::FFaceInput(), Params, Rng) == EFaceExpression::Effort);

	// Effort wins over a blink: asking for it for a whole 8 s never shows a blink.
	Ceniza::FRng Other(FaceTestSeed);
	Ceniza::FFace Strained;
	bool bNeverBlinked = true;
	for (int32 Step = 0; Step < 8 * Ceniza::FixedStepHz; ++Step)
	{
		bNeverBlinked = bNeverBlinked && Strained.Step(Swing, Params, Other) == EFaceExpression::Effort;
	}
	TestTrue(TEXT("Effort is never replaced by a blink"), bNeverBlinked);

	// With no hold the effort ends with the blow.
	Ceniza::FFaceParams NoHold = Params;
	NoHold.EffortHold = 0.0;
	Ceniza::FRng Third(FaceTestSeed);
	Ceniza::FFace Brief;
	Brief.Step(Swing, NoHold, Third);
	TestTrue(TEXT("No hold: back to neutral at once"), Brief.Step(Ceniza::FFaceInput(), NoHold, Third) == EFaceExpression::Neutral);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
